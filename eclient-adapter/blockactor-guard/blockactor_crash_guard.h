#pragma once
// E-Client BlockActor render anti-crash, Android arm64 port of the Windows 1.20.51.1
// "MARCHE ANTI-CRASH BLOCKACTOR" patch (MelodyV2 / libhat / MinHook) attached by the user.
//
// What the Windows patch does:
//   - Hooks SignRenderer::render and BlockActorRenderDispatcher::render (PE RVAs 0x14834D0 /
//     dispatcher 0x1489130, 1.20.51.1 x64, 11-param __fastcall) behind SEH __try/__except.
//   - A malformed BlockActor (0xC0000005 reading [NULL+0x10]) is caught, its pointer is stored
//     in a circular 32-entry blacklist, and the actor is skipped on later frames instead of
//     crashing the game.
//
// What this is:
//   - 1.21.111.1 has no identifiable BlockActorRenderDispatcher by name or vtable in the
//     INTERNALCPP export (see INTERNALCPP_OFFSETS_1.21.111.1.json: BlockActorRenderer exists
//     but exposes no slots; ActorRenderDispatcher is the actor analogue). The crash site in
//     the Windows report is a different function than the dispatcher, so guarding the "render"
//     entry points that actually touch block-actor data covers the same fault path.
//   - Each INTERNALCPP-verified block-entity renderer slot (slot 3, the large verified
//     render-like body) is hooked through the existing A64HookFunction inline-hook machinery.
//     The hook enters the original under a POSIX signal guard (sigaction(SIGSEGV|SIGBUS) +
//     sigsetjmp/siglongjmp), the moral equivalent of the __except block. A fault inside the
//     guarded call is unwound back into the hook, the actor is skipped for this frame, and
//     the counter RecoveredCount() is bumped. The game never sees the exception.
//   - The 32-entry circular bad-actor blacklist is intentionally NOT ported: the dispatcher
//     hook that keyed it does not exist on Android, and keying it on the renderer hook's
//     third argument (blockActorRenderData) would blacklist a frame-constant or per-frame
//     recycled pointer, hiding every block entity on screen. The Windows SignRenderer half
//     of the original also called the original under SEH on every frame without blacklisting,
//     so per-frame recovery matches that behavior rather than guessing.
//
// Safety properties:
//   - Fail-open everywhere: if the pinned library cannot be found, the address fails the
//     executable-segment check, the first instruction is not a plausible prologue, the
//     SIGSEGV/SIGBUS handlers cannot be installed, or any candidate is rejected, the hook is
//     skipped and the rest are unaffected. A rejected anti-crash never blocks rendering,
//     exactly like the validation gate in eclientValidateTarget() refusing to install hooks
//     when the library does not match.
//   - Faults outside a guarded region are chained to the previous handler; if none is usable
//     (or it returns), the default disposition is restored and the fault is re-raised so the
//     system crash reporter and core dumps behave exactly as if the guard were absent.
//   - sigsetjmp/siglongjmp restore the full signal mask (savesigs=1), so recovering from a
//     fault never leaves SIGSEGV blocked on the render thread.
//   - Nested guards are supported up to kMaxGuardDepth; deeper nesting skips the call rather
//     than running it unguarded.
//
// Limitations (read before relying on this):
//   - Candidate addresses come from INTERNALCPP_OFFSETS_1.21.111.1.json, targeting the pinned
//     1.21.111.1 library (sha256 65b9a431...), treated as base-relative offsets, the same
//     convention libHope's Offsets64 uses with getAbsoluteAddress(). The export is not a
//     proof of function identity; installation therefore verifies (a) the offset lies inside
//     the pinned library's text segment, (b) the resolved address lies inside an executable
//     PT_LOAD segment of libminecraftpe.so via dl_iterate_phdr, and (c) the first
//     instruction is a plausible prologue (PACI* hint space, 64-bit STP/LDP pair class, or
//     sub sp, sp, #imm). If any candidate fails, it is skipped and logged; if all fail,
//     nothing is installed and the game runs normally.
//   - No alternate signal stack is installed: a stack-overflow fault inside a guarded call is
//     not recoverable. The Windows SEH path was no better here either.
//   - Only calls passing arguments in the eight integer and eight floating-point argument
//     registers can be wrapped (AAPCS64). Signatures with a ninth integer/FP argument (e.g.
//     the 11-parameter Windows dispatcher) cannot be wrapped from C++; hence the guard lives
//     on the renderer entry points. x8 (indirect result) is not forwarded, so a large
//     struct-returning callee would receive a stale x8 — the guarded renderers are void by
//     convention (the Windows originals are void), which this relies on.
//   - Skipping a faulting render mid-flight can leave the render context part-consumed.
//     That was also true of the Windows patch; visibility of the offending actor is lost for
//     the frame, and mod-free rendering elsewhere is unaffected.
//   - INTERNALCPP slot numbering (slot 3) is not a semantic signature; "render" is inferred
//     from size/prologue evidence and the class-name RTTI. On-device validation (open a world
//     with signs/item frames/banners) is still required before calling this tested.
//
// Verification status: compiles on host via tests/blockactor_crash_guard_test.cpp (guard
// logic and recovery are exercised with a genuinely faulting function); the arm64 hook layer
// is compile-checked only. No on-device run yet.
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <dlfcn.h>
#include <elf.h>
#include <fcntl.h>
#include <link.h>
#include <mutex>
#include <setjmp.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

#if defined(__has_include)
#  if __has_include(<android/log.h>)
#    include <android/log.h>
#    define ECLIENT_BCG_HAS_ANDROID_LOG 1
#  endif
#endif

namespace eclient_blockactor_guard {

[[maybe_unused]] static void Log(const char* format, ...) {
    char buffer[256];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
#if defined(ECLIENT_BCG_HAS_ANDROID_LOG)
    __android_log_print(ANDROID_LOG_ERROR, "EClient", "%s", buffer);
#else
    fputs(buffer, stderr);
    fputc('\n', stderr);
#endif
}

static std::atomic<uint32_t> g_recoveredCount{0};
static constexpr size_t kMaxGuardDepth = 4;
static thread_local sigjmp_buf g_guardJmp[kMaxGuardDepth];
static thread_local size_t g_guardDepth = 0;
static struct sigaction g_previousSegv{};
static struct sigaction g_previousBus{};

// Everything we learn about a fault, stashed by the handler and consumed either
// by the guarded hook (recovered) or by the chaining path (fatal). thread_local
// because renders happen on multiple threads.
struct FaultInfo {
    uintptr_t pc = 0;    // faulting instruction, 0 when unavailable (non-arm64 build)
    uintptr_t addr = 0;  // si_addr
    int sig = 0;
    int code = 0;        // si_code
    pid_t tid = 0;
};
static thread_local FaultInfo g_faultInfo{};

static void StashFaultInfo(int signalNumber, siginfo_t* info, void* ucontext) {
    g_faultInfo.sig = signalNumber;
    g_faultInfo.code = info ? info->si_code : 0;
    g_faultInfo.addr = info ? reinterpret_cast<uintptr_t>(info->si_addr) : 0;
#if defined(__aarch64__) && defined(__ANDROID__)
    // Verified against bionic uc_mcontext_t (platform_bionic libc/include/sys/ucontext.h):
    // aarch64 mcontext_t == kernel struct sigcontext { fault_address, regs[31], sp, pc, pstate }.
    if (ucontext) {
        const ucontext_t* uc = reinterpret_cast<const ucontext_t*>(ucontext);
        g_faultInfo.pc = uc->uc_mcontext.pc;
        if (g_faultInfo.addr == 0) {
            g_faultInfo.addr = uc->uc_mcontext.fault_address;
        }
    }
#else
    (void)ucontext;
#endif
#if defined(SYS_gettid)
    g_faultInfo.tid = static_cast<pid_t>(syscall(SYS_gettid));
#else
    g_faultInfo.tid = static_cast<pid_t>(getpid());
#endif
}

// Rate-limited recovery notice: first few recoveries are always logged, then every 64th.
[[maybe_unused]] static void LogRecovered(const char* name, uintptr_t thisPtr, uintptr_t dataPtr) {
    const uint32_t n = g_recoveredCount.load(std::memory_order_relaxed);
    if (n <= 4 || (n & 0x3F) == 0) {
        Log("[AntiCrash] recovered from render fault in %s (this=%p data=%p, total %u); actor skipped this frame",
            name, reinterpret_cast<void*>(thisPtr), reinterpret_cast<void*>(dataPtr), n);
    }
}

// ---- crash report files ----

static char g_dumpDir[512]{};
static std::atomic<uint32_t> g_dumpCount{0};
static std::atomic<bool> g_dumpDirReady{false};

[[maybe_unused]] static bool MkdirP(const char* path, mode_t mode) {
    char buffer[512];
    const size_t length = strlen(path);
    if (length == 0 || length >= sizeof(buffer)) return false;
    memcpy(buffer, path, length + 1);
    for (size_t i = 1; i <= length; ++i) {
        if (buffer[i] != '/' && buffer[i] != '\0') continue;
        char saved = buffer[i];
        buffer[i] = '\0';
        if (mkdir(buffer, mode) != 0 && errno != EEXIST) {
            buffer[i] = saved;
            return false;
        }
        buffer[i] = saved;
    }
    return true;
}

// Returns the package directory derived from /proc/self/cmdline
// ("com.mojang.minecraftpe" on device, anything with a dot on the host), falling
// back to the stock package when unavailable.
[[maybe_unused]] static bool DeriveDumpDir(char* out, size_t outSize) {
    char package[128] = {};
    bool havePackage = false;
    int fd = open("/proc/self/cmdline", O_RDONLY | O_CLOEXEC);
    if (fd >= 0) {
        char buffer[128] = {};
        ssize_t readBytes = read(fd, buffer, sizeof(buffer) - 1);
        close(fd);
        if (readBytes > 0) {
            while (readBytes > 0 && buffer[readBytes - 1] == '\0') --readBytes;
            buffer[readBytes] = '\0';
            if (strchr(buffer, '.') != nullptr && strchr(buffer, ' ') == nullptr &&
                strchr(buffer, '/') == nullptr) {
                memcpy(package, buffer, sizeof(package) - 1);
                havePackage = true;
            }
        }
    }
    if (!havePackage) return false;  // not an Android app process (e.g. host test): no dump dir
    int written = snprintf(out, outSize, "/data/data/%s/xal/eclient-anticrash", package);
    return written > 0 && static_cast<size_t>(written) < outSize;
}

// Prepares the crash-report directory (install time, not crash time). Pass `dir`
// to override the location (used by the host test).
[[maybe_unused]] static bool InitCrashDumps(const char* dir) {
    bool ready = false;
    if (dir != nullptr) {
        if (strlen(dir) < sizeof(g_dumpDir)) {
            strcpy(g_dumpDir, dir);
            ready = MkdirP(g_dumpDir, 0700);
        }
    } else if (!DeriveDumpDir(g_dumpDir, sizeof(g_dumpDir))) {
        Log("[AntiCrash] crash-report directory unavailable on this platform (not an app process); dump files disabled");
    } else {
        ready = MkdirP(g_dumpDir, 0700);
        if (!ready) {
            Log("[AntiCrash] could not create crash-report directory; crash txt files disabled");
        }
    }
    g_dumpDirReady.store(ready);
    if (ready) {
        Log("[AntiCrash] crash reports will be written to %s", g_dumpDir);
    }
    return ready;
}

// Writes one report. Called either after a recovered fault (normal context, full
// detail) or from the crashing handler before the previous handler runs (fatal,
// best effort). Never throws, never allocates beyond small stack buffers except
// for the FILE* stream itself.
[[maybe_unused]] static void WriteCrashReport(const char* kind, const char* name,
                                              uintptr_t thisPtr, uintptr_t dataPtr,
                                              const FaultInfo& info) {
    if (!g_dumpDirReady.load() && !InitCrashDumps(nullptr)) {
        return;
    }
    uint32_t n = g_dumpCount.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n > 64) return;  // enough diagnostics; don't fill storage
    time_t now = time(nullptr);
    char timestamp[32] = {};
    struct tm local{};
    if (localtime_r(&now, &local) != nullptr) {
        strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &local);
    }
    char path[768];
    if (snprintf(path, sizeof(path), "%s/%s-%ld-%u.txt", g_dumpDir, kind, static_cast<long>(now), n) <= 0) {
        return;
    }
    FILE* file = fopen(path, "w");
    if (!file) {
        Log("[AntiCrash] could not write %s (%s)", path, strerror(errno));
        return;
    }
    fprintf(file, "E-Client BlockActor anti-crash report\n");
    fprintf(file, "time: %s\n", timestamp);
    fprintf(file, "kind: %s\n", kind);
    fprintf(file, "renderer: %s\n", name);
    fprintf(file, "tid: %d\n", static_cast<int>(info.tid));
    fprintf(file, "signal: %d code: %d\n", info.sig, info.code);
    fprintf(file, "fault_address: 0x%lx\n", static_cast<unsigned long>(info.addr));
    fprintf(file, "fault_pc: 0x%lx\n", static_cast<unsigned long>(info.pc));
    if (info.pc != 0) {
        Dl_info module{};
        if (dladdr(reinterpret_cast<void*>(info.pc), &module) && module.dli_fbase != nullptr) {
            // The INTERNALCPP export reports ELF virtual addresses, which equal
            // base-relative offsets for this library, so this offset is directly
            // searchable in INTERNALCPP_OFFSETS_1.21.111.1.json.
            fprintf(file, "module: %s + 0x%lx\n",
                    module.dli_fname ? module.dli_fname : "?",
                    static_cast<unsigned long>(reinterpret_cast<uintptr_t>(info.pc) -
                                               reinterpret_cast<uintptr_t>(module.dli_fbase)));
        }
    }
    fprintf(file, "this: 0x%lx\n", static_cast<unsigned long>(thisPtr));
    fprintf(file, "render_data: 0x%lx\n", static_cast<unsigned long>(dataPtr));
    fprintf(file, "recovered_total: %u\n", g_recoveredCount.load(std::memory_order_relaxed));
    fprintf(file, "note: match fault_pc/module offset against INTERNALCPP_OFFSETS_1.21.111.1.json to identify the faulting function.\n");
    fclose(file);
    Log("[AntiCrash] wrote crash report %s", path);
}

// Recovered fault: full detail, called from the guarded hook after the longjmp.
[[maybe_unused]] static void DumpRecovered(const char* name, uintptr_t thisPtr, uintptr_t dataPtr) {
    WriteCrashReport("recovered", name, thisPtr, dataPtr, g_faultInfo);
}

// Fatal fault: written from inside the signal handler, so this path uses only
// async-signal-safe calls (open/write/close + manual formatting on the stack, no
// stdio, no malloc, no dladdr, no Log). Recovered-path reports keep the richer
// stdio writer because they run in normal context.
static void AppendRaw(char*& cursor, size_t& remaining, const char* text) {
    const size_t length = strlen(text);
    if (length > remaining) return;
    memcpy(cursor, text, length);
    cursor += length;
    remaining -= length;
}

static void AppendHexRaw(char*& cursor, size_t& remaining, uintptr_t value) {
    char digits[18];
    size_t count = 0;
    if (value == 0) digits[count++] = '0';
    while (value != 0 && count < sizeof(digits)) {
        digits[count++] = "0123456789abcdef"[value & 0xF];
        value >>= 4;
    }
    if (count + 2 > remaining) return;
    *cursor++ = '0';
    *cursor++ = 'x';
    remaining -= 2;
    while (count > 0) {
        *cursor++ = digits[--count];
        --remaining;
    }
}

static void AppendDecRaw(char*& cursor, size_t& remaining, unsigned long value) {
    char digits[20];
    size_t count = 0;
    if (value == 0) digits[count++] = '0';
    while (value != 0 && count < sizeof(digits)) {
        digits[count++] = static_cast<char>('0' + (value % 10));
        value /= 10;
    }
    if (count > remaining) return;
    while (count > 0) {
        *cursor++ = digits[--count];
        --remaining;
    }
}

[[maybe_unused]] static void DumpUnguarded(int signalNumber, siginfo_t* info, void* ucontext) {
    if (!g_dumpDirReady.load()) return;
    static std::atomic<uint32_t> unguardedCount{0};
    uint32_t n = unguardedCount.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n > 8) return;  // crashing already; don't cascade
    StashFaultInfo(signalNumber, info, ucontext);
    const FaultInfo& fault = g_faultInfo;

    char contents[2048];
    char* cursor = contents;
    size_t remaining = sizeof(contents);
    AppendRaw(cursor, remaining, "E-Client BlockActor anti-crash report\n");
    AppendRaw(cursor, remaining, "kind: unguarded\n");
    AppendRaw(cursor, remaining, "renderer: <unguarded fault>\n");
    AppendRaw(cursor, remaining, "tid: ");
    AppendDecRaw(cursor, remaining, static_cast<unsigned long>(fault.tid));
    AppendRaw(cursor, remaining, "\nsignal: ");
    AppendDecRaw(cursor, remaining, static_cast<unsigned long>(fault.sig));
    AppendRaw(cursor, remaining, " code: ");
    AppendDecRaw(cursor, remaining, static_cast<unsigned long>(fault.code));
    AppendRaw(cursor, remaining, "\nfault_address: ");
    AppendHexRaw(cursor, remaining, fault.addr);
    AppendRaw(cursor, remaining, "\nfault_pc: ");
    AppendHexRaw(cursor, remaining, fault.pc);
    AppendRaw(cursor, remaining,
              "\nnote: this fault was NOT recovered; the process is crashing. "
              "If fault_pc is inside libminecraftpe.so, subtract the library load base and "
              "match the offset against INTERNALCPP_OFFSETS_1.21.111.1.json.\n");

    long now = static_cast<long>(time(nullptr));  // time() is not formally signal-safe but never touches the heap
    char path[768];
    // snprintf on the stack is fine here (no allocation); alternative would be hand-formatting.
    int pathLength = snprintf(path, sizeof(path), "%s/unguarded-%ld-%u.txt", g_dumpDir, now, n);
    if (pathLength <= 0 || static_cast<size_t>(pathLength) >= sizeof(path)) return;
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return;
    ssize_t written = write(fd, contents, sizeof(contents) - remaining);
    (void)written;
    close(fd);
}

// POSIX equivalent of the __except handler: unwind to the innermost guarded call.
[[maybe_unused]] static void HandleFault(int signalNumber, siginfo_t* info, void* ucontext) {
    if (g_guardDepth > 0) {
        StashFaultInfo(signalNumber, info, ucontext);
        siglongjmp(g_guardJmp[g_guardDepth - 1], 1);
    }
    // Not a guarded fault: leave a crash report, then defer to the previous handler,
    // but never return into the faulting instruction (that would spin forever on the
    // fault). If the previous handler returns or none is usable, restore the default
    // disposition and re-raise.
    DumpUnguarded(signalNumber, info, ucontext);
    struct sigaction* previous = signalNumber == SIGBUS ? &g_previousBus : &g_previousSegv;
    if ((previous->sa_flags & SA_SIGINFO) != 0 && previous->sa_sigaction != nullptr) {
        previous->sa_sigaction(signalNumber, info, ucontext);
    } else if (previous->sa_handler != nullptr && previous->sa_handler != SIG_DFL &&
               previous->sa_handler != SIG_IGN) {
        previous->sa_handler(signalNumber);
    }
    signal(signalNumber, SIG_DFL);
    raise(signalNumber);
}

// Runs functor under the signal guard; returns false if a fault was recovered.
template <typename Functor>
[[maybe_unused]] static bool GuardCall(Functor&& functor) {
    if (g_guardDepth >= kMaxGuardDepth) {
        Log("[AntiCrash] guard nesting limit reached; skipping guarded render call");
        return false;
    }
    if (sigsetjmp(g_guardJmp[g_guardDepth], 1) == 0) {
        ++g_guardDepth;
        functor();
        --g_guardDepth;
        return true;
    }
    --g_guardDepth;
    g_recoveredCount.fetch_add(1, std::memory_order_relaxed);
    return false;
}

[[maybe_unused]] static bool InstallCrashRecovery() {
    static std::atomic<bool> installed{false};
    bool expected = false;
    if (!installed.compare_exchange_strong(expected, true)) {
        return true;  // already installed
    }
    // Prepare the report directory now; crash time is too late for mkdir.
    if (!g_dumpDirReady.load()) {
        InitCrashDumps(nullptr);
    }
    struct sigaction action{};
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_SIGINFO;  // no SA_NODEFER: sigsetjmp(…, 1) restores the mask on recovery
    action.sa_sigaction = &HandleFault;
    if (sigaction(SIGSEGV, &action, &g_previousSegv) != 0) {
        installed.store(false);
        Log("[AntiCrash] could not install SIGSEGV handler; block-actor anti-crash disabled");
        return false;
    }
    if (sigaction(SIGBUS, &action, &g_previousBus) != 0) {
        sigaction(SIGSEGV, &g_previousSegv, nullptr);
        installed.store(false);
        Log("[AntiCrash] could not install SIGBUS handler; block-actor anti-crash disabled");
        return false;
    }
    return true;
}

// Used by the host test to leave the process handlers untouched.
[[maybe_unused]] static bool RestoreCrashRecovery() {
    if (sigaction(SIGSEGV, &g_previousSegv, nullptr) != 0) return false;
    if (sigaction(SIGBUS, &g_previousBus, nullptr) != 0) return false;
    return true;
}

[[maybe_unused]] static uint32_t RecoveredCount() {
    return g_recoveredCount.load(std::memory_order_relaxed);
}

#if defined(__aarch64__)
// ---------------- arm64 hook layer ----------------

// INTERNALCPP 1.21.111.1 reports these functions as ELF virtual addresses of the pinned
// library (AArch64). They are used as base-relative offsets with getAbsoluteAddress(), the
// same convention as libHope's Offsets64. Every candidate is checked at install time before
// it is hooked; see the header comment for the exact checks and their limits.
static constexpr uintptr_t kTextStart = 0x4fd5240;
static constexpr uintptr_t kTextEnd = 0xfe1227cULL;  // textAddress + textSize (0x4fd5240 + 182702140)

using GuardedRenderFn = void (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t,
                                  uintptr_t, uintptr_t, uintptr_t, float, float, float, float,
                                  float, float, float, float);

[[maybe_unused]] static bool SafeReadBytes(uintptr_t address, void* out, size_t size) {
    struct iovec local{out, size}, remote{reinterpret_cast<void*>(address), size};
    return process_vm_readv(getpid(), &local, 1, &remote, 1, 0) == static_cast<ssize_t>(size);
}

struct ExecutableRange {
    const char* name;
    uintptr_t address;
    bool inside = false;
    bool executable = false;
};

[[maybe_unused]] static int FindExecutableRange(struct dl_phdr_info* info, size_t, void* data) {
    auto* range = static_cast<ExecutableRange*>(data);
    const char* baseName = strrchr(info->dlpi_name, '/');
    baseName = baseName ? baseName + 1 : info->dlpi_name;
    if (strcmp(baseName, range->name) != 0) return 0;
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const Elf64_Phdr& ph = info->dlpi_phdr[i];
        if (ph.p_type != PT_LOAD) continue;
        uintptr_t start = info->dlpi_addr + ph.p_vaddr;
        uintptr_t end = start + ph.p_memsz;
        if (range->address >= start && range->address < end) {
            range->inside = true;
            if ((ph.p_flags & PF_X) != 0) range->executable = true;
        }
    }
    return 0;
}

// dl_iterate_phdr + byte checks; the address itself is never dereferenced by this process
// (process_vm_readv is used so a bad address fails cleanly instead of faulting here).
[[maybe_unused]] static bool PrologueLooksPlausible(uintptr_t offset) {
    if (offset < kTextStart || offset >= kTextEnd) return false;
    uintptr_t address = getAbsoluteAddress(MineLib, offset);
    if (address == 0) return false;
    ExecutableRange range{"libminecraftpe.so", address, false, false};
    // dl_iterate_phdr's return value is callback-order dependent; the flags are the result.
    dl_iterate_phdr(&FindExecutableRange, &range);
    if (!range.inside || !range.executable) return false;
    unsigned char bytes[4] = {};
    if (!SafeReadBytes(address, bytes, sizeof(bytes))) return false;
    uint32_t instruction = static_cast<uint32_t>(bytes[0]) | (static_cast<uint32_t>(bytes[1]) << 8) |
                           (static_cast<uint32_t>(bytes[2]) << 16) | (static_cast<uint32_t>(bytes[3]) << 24);
    // PACI* hint-space prologues (e.g. paciasp used by address-signed builds).
    if ((instruction & 0xFFFFFC00u) == 0xD5032000u) return true;
    // 64-bit STP/LDP pair class used as a frame prologue (stp xN, xM, [sp, ...] variants).
    if ((instruction & 0xFE000000u) == 0xA8000000u || (instruction & 0xFE000000u) == 0xE8000000u) return true;
    // sub sp, sp, #imm (common frame-less prologue in optimized builds; Rn and Rd both sp).
    if ((instruction & 0xFF0003FFu) == 0xD10003FFu) return true;
    return false;
}

#define ECLIENT_BCG_RENDERER(NAME, OFFSET)                                                  \
    static GuardedRenderFn g_original##NAME = nullptr;                                       \
    static void hk##NAME(uintptr_t a0, uintptr_t a1, uintptr_t a2, uintptr_t a3,             \
                         uintptr_t a4, uintptr_t a5, uintptr_t a6, uintptr_t a7,             \
                         float v0, float v1, float v2, float v3,                             \
                         float v4, float v5, float v6, float v7) {                           \
        GuardedRenderFn original = g_original##NAME;                                         \
        if (!original) return;                                                               \
        if (!GuardCall([&]() {                                                               \
                original(a0, a1, a2, a3, a4, a5, a6, a7,                                      \
                         v0, v1, v2, v3, v4, v5, v6, v7);                                     \
            })) {                                                                            \
            LogRecovered(#NAME, a0, a2);                                                     \
            DumpRecovered(#NAME, a0, a2);                                                    \
        }                                                                                    \
    }

ECLIENT_BCG_RENDERER(SignRenderer, 0x7c7d624)
ECLIENT_BCG_RENDERER(HangingSignRenderer, 0x7cb79b4)
ECLIENT_BCG_RENDERER(ItemFrameRenderer, 0x678c40c)
ECLIENT_BCG_RENDERER(BannerRenderer, 0x7ca3db4)
ECLIENT_BCG_RENDERER(SkullBlockRenderer, 0x7c80bf8)
ECLIENT_BCG_RENDERER(BeaconRenderer, 0x7ca6b28)
ECLIENT_BCG_RENDERER(BedRenderer, 0x7ca82d0)
ECLIENT_BCG_RENDERER(ShulkerBoxRenderer, 0x7c7b46c)
ECLIENT_BCG_RENDERER(LecternRenderer, 0x7cb8234)
ECLIENT_BCG_RENDERER(EnchantingTableRenderer, 0x7cb5d68)
ECLIENT_BCG_RENDERER(DecoratedPotRenderer, 0x7cb3a78)
ECLIENT_BCG_RENDERER(CampfireBlockRenderer, 0x7cabc60)
ECLIENT_BCG_RENDERER(BellBlockActorRenderer, 0x7ca8d44)
ECLIENT_BCG_RENDERER(PistonBlockActorRenderer, 0x7cba8a4)
ECLIENT_BCG_RENDERER(MovingBlockActorRenderer, 0x7cb94a0)
ECLIENT_BCG_RENDERER(CopperGolemStatueRenderer, 0x7c79100)
ECLIENT_BCG_RENDERER(ShelfRenderer, 0x679ccdc)
ECLIENT_BCG_RENDERER(BrushableBlockRenderer, 0x7cab5d0)
ECLIENT_BCG_RENDERER(ChalkboardRenderer, 0x7cacbec)
ECLIENT_BCG_RENDERER(EndGatewayRenderer, 0x500194c)

struct RendererEntry {
    const char* name;
    uintptr_t offset;
    GuardedRenderFn hook;
    GuardedRenderFn* original;
};

#define ECLIENT_BCG_ENTRY(NAME, OFFSET) {#NAME "::render", OFFSET, &hk##NAME, &g_original##NAME},

static const RendererEntry kRenderers[] = {
    ECLIENT_BCG_ENTRY(SignRenderer, 0x7c7d624)
    ECLIENT_BCG_ENTRY(HangingSignRenderer, 0x7cb79b4)
    ECLIENT_BCG_ENTRY(ItemFrameRenderer, 0x678c40c)
    ECLIENT_BCG_ENTRY(BannerRenderer, 0x7ca3db4)
    ECLIENT_BCG_ENTRY(SkullBlockRenderer, 0x7c80bf8)
    ECLIENT_BCG_ENTRY(BeaconRenderer, 0x7ca6b28)
    ECLIENT_BCG_ENTRY(BedRenderer, 0x7ca82d0)
    ECLIENT_BCG_ENTRY(ShulkerBoxRenderer, 0x7c7b46c)
    ECLIENT_BCG_ENTRY(LecternRenderer, 0x7cb8234)
    ECLIENT_BCG_ENTRY(EnchantingTableRenderer, 0x7cb5d68)
    ECLIENT_BCG_ENTRY(DecoratedPotRenderer, 0x7cb3a78)
    ECLIENT_BCG_ENTRY(CampfireBlockRenderer, 0x7cabc60)
    ECLIENT_BCG_ENTRY(BellBlockActorRenderer, 0x7ca8d44)
    ECLIENT_BCG_ENTRY(PistonBlockActorRenderer, 0x7cba8a4)
    ECLIENT_BCG_ENTRY(MovingBlockActorRenderer, 0x7cb94a0)
    ECLIENT_BCG_ENTRY(CopperGolemStatueRenderer, 0x7c79100)
    ECLIENT_BCG_ENTRY(ShelfRenderer, 0x679ccdc)
    ECLIENT_BCG_ENTRY(BrushableBlockRenderer, 0x7cab5d0)
    ECLIENT_BCG_ENTRY(ChalkboardRenderer, 0x7cacbec)
    ECLIENT_BCG_ENTRY(EndGatewayRenderer, 0x500194c)
};

#undef ECLIENT_BCG_ENTRY
#undef ECLIENT_BCG_RENDERER

// Called from hack_thread after target validation. Installs the SIGSEGV/SIGBUS guard and
// hooks every candidate that passes the install-time checks; everything else is skipped.
[[maybe_unused]] static void InstallHooks() {
    static std::once_flag once;
    std::call_once(once, []() {
        if (!InstallCrashRecovery()) {
            return;
        }
        int installed = 0, rejected = 0;
        for (const RendererEntry& entry : kRenderers) {
            if (!PrologueLooksPlausible(entry.offset)) {
                Log("[AntiCrash] skipped %s at +%p: failed install-time checks", entry.name,
                    reinterpret_cast<void*>(entry.offset));
                ++rejected;
                continue;
            }
            uintptr_t address = getAbsoluteAddress(MineLib, entry.offset);
            A64HookFunction(reinterpret_cast<void*>(address),
                            reinterpret_cast<void*>(entry.hook),
                            reinterpret_cast<void**>(entry.original));
            ++installed;
        }
        Log("[AntiCrash] block-actor render guard hooked %d renderer(s), %d skipped", installed, rejected);
    });
}
#else
// Non-arm64 builds keep the module importable but inert.
inline void InstallHooks() {}
#endif

}  // namespace eclient_blockactor_guard
