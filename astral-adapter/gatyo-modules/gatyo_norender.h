#pragma once
// No Render, ported from the archived Gatyo source (norender_gatyo.h).
// Stops drawing entities, block-entities (chests, signs, heads...),
// particles and weather. Like the original, it drives the game's own
// developer options, which the 1.21.111 renderer still reads every frame
// (LevelRendererPlayer: getOption(0x117..0x11B) and BoolOption::getValue).
//
// The options live in Options as an array of Option* at +0x18 indexed by
// OptionID (BaseOptions::getOption, 0x6C6A658). A BoolOption's value is at
// +0x10; if another option overrides it (info +8 -> +0x148) the override
// wins, mirroring BoolOption::getValue (0xA061EFC).
//
// Only touched while in a world, and restored to "off" on world leave,
// module disable or panic, from ClientInstance_onTick before the panic cut.
#include <sys/uio.h>
#include <unistd.h>

// Menu-facing toggles (global, like the rest of the adapter modules).
bool noRender = false, noRenderEntities = true, noRenderBlockEntities = true, noRenderParticles = true, noRenderWeather = true;

#if defined(__aarch64__)
namespace astral_norender {
	enum : uintptr_t {
		OptionsVtable = 0x1003B608,  // _ZTV7Options + 0x10
	};
	static const int kClientOptions = 0x338;  // ClientInstance -> Options* (as read by LevelRendererPlayer)
	static const int kOptionsArray = 0x18, kOptionInfo = 0x8, kInfoOverride = 0x148, kBoolValue = 0x10;
	static const int kIds[4] = {
		0x117,  // options.dev_disableRenderEntities
		0x118,  // options.dev_disableRenderBlockEntities
		0x119,  // options.dev_disableRenderParticles
		0x11B,  // options.dev_disableRenderWeather
	};

	// Read that fails instead of crashing on an invalid address.
	static bool SafeRead(uintptr_t address, void* out, size_t size) {
		struct iovec local = {out, size}, remote = {(void*)address, size};
		return process_vm_readv(getpid(), &local, 1, &remote, 1, 0) == (ssize_t)size;
	}

	static uintptr_t Base() {
		static uintptr_t base = 0;
		if (!base) base = getAbsoluteAddress(MineLib, 0);
		return base;
	}

	static uintptr_t g_options = 0;
	static bool* g_values[4] = {};
	static bool g_applied[4] = {};
	static int g_retry = 0;

	static bool IsOptions(uintptr_t p) {
		uintptr_t vtable = 0;
		return p && (p & 7) == 0 && SafeRead(p, &vtable, 8) && Base() && vtable == Base() + OptionsVtable;
	}

	// Options of the ClientInstance: first where the renderer reads it, then
	// any aligned field in the first 4 KB.
	static uintptr_t FindOptions(ClientInstance* ci) {
		uintptr_t base = (uintptr_t)ci, p = 0;
		if (SafeRead(base + kClientOptions, &p, 8) && IsOptions(p)) return p;
		for (int offset = 8; offset < 0x1000; offset += 8) {
			if (SafeRead(base + offset, &p, 8) && IsOptions(p)) return p;
		}
		return 0;
	}

	static bool* OptionValue(uintptr_t options, int id) {
		uintptr_t option = 0;
		if (!SafeRead(options + kOptionsArray + id * 8, &option, 8) || !option) return nullptr;
		for (int depth = 0; depth < 8; depth++) {
			uintptr_t info = 0, replacement = 0;
			if (!SafeRead(option + kOptionInfo, &info, 8) || !info) break;
			if (!SafeRead(info + kInfoOverride, &replacement, 8) || !replacement) break;
			option = replacement;
		}
		return (bool*)(option + kBoolValue);
	}

	// From ClientInstance::onTick, before the panic cut.
	void NoRenderOnClientTick(ClientInstance* ci) {
		bool active = noRender && !panic && !inMenu;
		bool want[4] = {active && noRenderEntities, active && noRenderBlockEntities, active && noRenderParticles, active && noRenderWeather};
		bool needed = false;
		for (int i = 0; i < 4; i++) needed = needed || want[i] || g_applied[i];
		if (!needed || !ci) return;
		if (!g_options) {
			if (g_retry > 0) {
				g_retry--;
				return;
			}
			g_options = FindOptions(ci);
			if (!g_options) {
				g_retry = 200;  // ~10 s
				return;
			}
			for (int i = 0; i < 4; i++) g_values[i] = OptionValue(g_options, kIds[i]);
		}
		for (int i = 0; i < 4; i++) {
			bool* value = g_values[i];
			if (!value) continue;
			// Also rewrite when the game turned it back off on its own.
			if (want[i] != g_applied[i] || (want[i] && !*value)) *value = want[i];
			g_applied[i] = want[i];
		}
	}
}  // namespace astral_norender
#else
namespace astral_norender {
inline void NoRenderOnClientTick(ClientInstance*) {}
}  // namespace astral_norender
#endif

namespace astral_norender {
// Settings panel for No Render.
#include "setting_desc.h"
static void ui() {
	bool on = noRender;
	if (ImGui::Checkbox("No Render", &on)) noRender = on;
	astral_desc("Hide selected things the game draws.");
	ImGui::TextWrapped("Stops the game drawing the selected things via its own developer options. Restored on panic, menu or module disable.");
	ImGui::Checkbox("Entities", &noRenderEntities); ImGui::SameLine();
	ImGui::Checkbox("Block entities", &noRenderBlockEntities);
	astral_desc("Hide entities / block entities.");
	ImGui::Checkbox("Particles", &noRenderParticles); ImGui::SameLine();
	ImGui::Checkbox("Weather", &noRenderWeather);
	astral_desc("Hide particles / weather.");
}
}  // namespace astral_norender
