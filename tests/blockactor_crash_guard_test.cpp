// Host-side test for the BlockActor render anti-crash guard.
// Exercises the portable core of eclient-adapter/blockactor-guard/blockactor_crash_guard.h:
// a genuinely faulting "render" function (read at NULL+0x10, the shape of the reported
// Windows crash) called under the POSIX signal guard must be recovered, the caller must
// continue, and the signal mask must remain usable afterwards.
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../eclient-adapter/blockactor-guard/blockactor_crash_guard.h"

namespace {
using namespace eclient_blockactor_guard;

std::atomic<int> g_goodCalls{0};
uintptr_t g_seenArgs[8]{};
float g_seenFloats[8]{};

void goodRender(uintptr_t a0, uintptr_t a1, uintptr_t a2, uintptr_t a3,
                uintptr_t a4, uintptr_t a5, uintptr_t a6, uintptr_t a7,
                float v0, float v1, float v2, float v3,
                float v4, float v5, float v6, float v7) {
    g_seenArgs[0] = a0; g_seenArgs[1] = a1; g_seenArgs[2] = a2; g_seenArgs[3] = a3;
    g_seenArgs[4] = a4; g_seenArgs[5] = a5; g_seenArgs[6] = a6; g_seenArgs[7] = a7;
    g_seenFloats[0] = v0; g_seenFloats[1] = v1; g_seenFloats[2] = v2; g_seenFloats[3] = v3;
    g_seenFloats[4] = v4; g_seenFloats[5] = v5; g_seenFloats[6] = v6; g_seenFloats[7] = v7;
    g_goodCalls.fetch_add(1);
}

// Mirrors the reported fault: read from NULL + 0x10 ("leyendo 0x0 + 0x10").
void faultingRender() {
    uintptr_t base = 0;  // a null BlockActor/renderer sub-object
    const uintptr_t value = *reinterpret_cast<const volatile uintptr_t*>(base + 0x10);
    (void)value;
    g_goodCalls.fetch_add(1);  // must never run
}

// A fault that happens nested inside an already-guarded region.
void nestedFaultingRender() {
    uintptr_t base = 0;
    const uintptr_t value = *reinterpret_cast<const volatile uintptr_t*>(base + 0x10);
    (void)value;
    g_goodCalls.fetch_add(100);  // must never run
}

}  // namespace

int main() {
    const char* dumpDir = "/tmp/eclient-bcg-test-dumps";
    std::error_code ignored;
    std::filesystem::remove_all(dumpDir, ignored);  // clean slate from any previous run
    assert(g_recoveredCount.load() == 0);
    assert(InstallCrashRecovery());
    assert(InstallCrashRecovery());  // idempotent
    assert(InitCrashDumps(dumpDir));

    // 1. Well-behaved call passes through with every argument register intact.
    g_goodCalls = 0;
    bool ok = GuardCall([&]() {
        goodRender(0x1000, 0x2000, 0x3000, 0x4000, 0x5000, 0x6000, 0x7000, 0x8000,
                   1.5f, 2.5f, 3.5f, 4.5f, 5.5f, 6.5f, 7.5f, 8.5f);
    });
    assert(ok);
    assert(g_goodCalls.load() == 1);
    for (int i = 0; i < 8; ++i) {
        assert(g_seenArgs[i] == static_cast<uintptr_t>(0x1000 * (i + 1)));
        assert(g_seenFloats[i] == static_cast<float>(i + 1) + 0.5f);
    }

    // 2. The faulting render is recovered; the body never completes, and the
    //    recovery counter increments exactly once.
    g_goodCalls = 0;
    ok = GuardCall([&]() { faultingRender(); });
    assert(!ok);
    assert(g_goodCalls.load() == 0);
    assert(RecoveredCount() == 1);

    // 2b. A crash report is written: the renderer name, the fault address and the
    //     recovery counter all land in the txt file.
    DumpRecovered("TestRenderer", 0xdeadbeef, 0xcafebabe);
    {
        std::vector<std::string> reports;
        for (const auto& entry : std::filesystem::directory_iterator(dumpDir)) {
            if (entry.is_regular_file() && entry.path().string().find("recovered-") != std::string::npos) {
                reports.push_back(entry.path().string());
            }
        }
        assert(reports.size() == 1);
        std::ifstream file(reports[0]);
        const std::string contents{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        assert(contents.find("renderer: TestRenderer") != std::string::npos);
        assert(contents.find("fault_address: 0x10") != std::string::npos);
        assert(contents.find("recovered_total: 1") != std::string::npos);
        std::error_code removeError;
        std::filesystem::remove(reports[0], removeError);
    }

    // 3. Signals are not left masked: an ordinary guarded call right after a
    //    fault behaves normally.
    g_goodCalls = 0;
    ok = GuardCall([&]() { goodRender(1, 2, 3, 4, 5, 6, 7, 8, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f); });
    assert(ok);
    assert(g_goodCalls.load() == 1);
    assert(RecoveredCount() == 1);

    // 4. Nested guards: the inner fault is recovered, the outer call keeps going.
    g_goodCalls = 0;
    bool innerOk = true;
    ok = GuardCall([&]() {
        innerOk = GuardCall([&]() { nestedFaultingRender(); });
        g_goodCalls.fetch_add(1);  // outer body continues after the inner recovery
    });
    assert(ok);
    assert(!innerOk);
    assert(g_goodCalls.load() == 1);
    assert(RecoveredCount() == 2);

    // 5. Depth limit: calls beyond kMaxGuardDepth are skipped, never run unguarded.
    std::atomic<int> depthMark{0};
    auto recurse = [&](auto&& self, size_t depth) -> void {
        if (depth == 0) return;
        GuardCall([&]() {
            depthMark.fetch_add(1);
            self(self, depth - 1);
        });
    };
    recurse(recurse, kMaxGuardDepth);
    assert(depthMark.load() == static_cast<int>(kMaxGuardDepth));
    // Nested to the limit; the next GuardCall refuses and the body never runs.
    bool refused = false, ranInner = false;
    bool depthOk = GuardCall([&]() {        // depth 1
        GuardCall([&]() {                  // depth 2
            GuardCall([&]() {              // depth 3
                GuardCall([&]() {          // depth 4
                    refused = !GuardCall([&]() { ranInner = true; });
                });
            });
        });
    });
    assert(depthOk);
    assert(refused);
    assert(!ranInner);

    // 6. The logging path reads the counter without changing it.
    LogRecovered("TestRenderer", 0xdeadbeef, 0xcafebabe);
    assert(RecoveredCount() == 2);

    assert(RestoreCrashRecovery());
    std::error_code cleanup;
    std::filesystem::remove_all(dumpDir, cleanup);
    std::puts("blockactor_crash_guard_test: OK");
    return 0;
}
