#pragma once
// Astral visual identity: the Gatyo palette, theme, ImGui style and shared
// flow/RGB colors, vendored from theme_gatyo.h. Nothing else defines
// interface colors: everything goes through GatyoGetPalette().
// Adapted for Astral: the Liquid Glass path (GL materials, not in this tree)
// is removed, and a new default theme "Astral" (deep space violet, theme 7)
// is added alongside the original six plus Manual.

#include <cmath>

struct GatyoPalette {
	ImVec4 bg;
	ImVec4 panel;
	ImVec4 border;
	ImVec4 text;
	ImVec4 muted;
	ImVec4 accent;
	ImVec4 secondary;
	ImVec4 hover;
	ImVec4 off;
	bool light;
};

static inline ImVec4 GatyoRgb(int r, int g, int b, int a = 255) {
	return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
}

static inline ImVec4 GatyoRgb(const float* c, float a = 1.0f) {
	return ImVec4(c[0], c[1], c[2], a);
}

static inline ImVec4 GatyoAlpha(ImVec4 c, float a) {
	c.w = a;
	return c;
}

static inline ImVec4 GatyoMix(const ImVec4& a, const ImVec4& b, float t) {
	return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
}

static inline ImU32 GatyoU32(const ImVec4& c) {
	return ImGui::ColorConvertFloat4ToU32(c);
}

// Fixed state colors (player list, errors, ESP health). None is pure white/black.
namespace GatyoState {
	static const ImVec4 Danger   = GatyoRgb(244, 96, 128);
	static const ImVec4 Friend   = GatyoRgb(125, 211, 252);
	static const ImVec4 Bot      = GatyoRgb(252, 211, 77);
	static const ImVec4 Healthy  = GatyoRgb(110, 231, 160);
	static const ImVec4 Warning  = GatyoRgb(251, 191, 36);
	static const ImVec4 Shadow   = GatyoRgb(16, 6, 6);
}

struct GatyoAccentPreset {
	int r, g, b;
};

static const GatyoAccentPreset kAccentPresets[] = {
	{255, 70, 66},    // brasa
	{255, 138, 40},   // atardecer
	{250, 200, 60},   // oro
	{205, 32, 74},    // carmesi
	{255, 105, 140},  // rosa
	{110, 199, 255},  // hielo
	{63, 222, 160},   // jade
};
static const char* const kAccentPresetNames[] = {
	"Brasa", "Atardecer", "Oro", "Carmesi", "Rosa", "Hielo", "Jade",
};
static const char* const kThemeNames[] = {
	"Gatyo", "Oscuro", "Claro", "Manual", "Medianoche", "Bosque", "AMOLED", "Astral",
};

GatyoPalette GatyoGetPalette() {
	GatyoPalette p;
	p.light = false;

	switch (uiTheme) {
		case 1: // Oscuro: carbon neutro, tinte calido leve
			p.bg        = GatyoRgb(18, 15, 14);
			p.panel     = GatyoRgb(34, 28, 26);
			p.border    = GatyoRgb(88, 72, 66);
			p.text      = GatyoRgb(240, 236, 232);
			p.muted     = GatyoRgb(172, 156, 148);
			p.secondary = GatyoRgb(251, 176, 90);
			p.off       = GatyoRgb(62, 52, 48);
			break;
		case 2: // Claro: rosa tibio, nunca blanco puro
			p.bg        = GatyoRgb(248, 240, 238);
			p.panel     = GatyoRgb(242, 222, 218);
			p.border    = GatyoRgb(216, 160, 150);
			p.text      = GatyoRgb(58, 22, 20);
			p.muted     = GatyoRgb(140, 86, 78);
			p.secondary = GatyoRgb(222, 92, 74);
			p.off       = GatyoRgb(228, 196, 190);
			p.light     = true;
			break;
		case 3: // Manual
			p.bg        = GatyoRgb(uiManualBg);
			p.panel     = GatyoRgb(uiManualPanel);
			p.border    = GatyoRgb(uiManualBorder);
			p.text      = GatyoRgb(uiManualText);
			p.muted     = GatyoRgb(uiManualMuted);
			p.secondary = GatyoRgb(uiManualSecondary);
			p.off       = GatyoRgb(uiManualOff);
			p.light     = (uiManualBg[0] + uiManualBg[1] + uiManualBg[2]) > 1.8f;
			break;
		case 4: // Medianoche: azul profundo
			p.bg        = GatyoRgb(10, 14, 30);
			p.panel     = GatyoRgb(20, 28, 54);
			p.border    = GatyoRgb(52, 72, 132);
			p.text      = GatyoRgb(232, 238, 255);
			p.muted     = GatyoRgb(150, 166, 210);
			p.secondary = GatyoRgb(125, 211, 252);
			p.off       = GatyoRgb(38, 48, 84);
			break;
		case 5: // Bosque: verdes apagados
			p.bg        = GatyoRgb(12, 22, 18);
			p.panel     = GatyoRgb(24, 40, 32);
			p.border    = GatyoRgb(56, 104, 80);
			p.text      = GatyoRgb(232, 248, 238);
			p.muted     = GatyoRgb(160, 200, 176);
			p.secondary = GatyoRgb(190, 242, 100);
			p.off       = GatyoRgb(40, 64, 52);
			break;
		case 6: // AMOLED: negro casi puro, bordes finos
			p.bg        = GatyoRgb(6, 4, 4);
			p.panel     = GatyoRgb(16, 12, 12);
			p.border    = GatyoRgb(58, 40, 38);
			p.text      = GatyoRgb(242, 238, 234);
			p.muted     = GatyoRgb(150, 132, 126);
			p.secondary = GatyoRgb(251, 176, 90);
			p.off       = GatyoRgb(36, 26, 24);
			break;
		case 7: // Astral: deep space violet (default)
			p.bg        = GatyoRgb(16, 12, 28);
			p.panel     = GatyoRgb(28, 22, 48);
			p.border    = GatyoRgb(76, 60, 128);
			p.text      = GatyoRgb(238, 232, 255);
			p.muted     = GatyoRgb(170, 158, 208);
			p.secondary = GatyoRgb(150, 220, 255);   // ice
			p.off       = GatyoRgb(52, 42, 84);
			break;
		default: // Gatyo: carbon tibio con brasas
			p.bg        = GatyoRgb(24, 10, 10);
			p.panel     = GatyoRgb(46, 20, 20);
			p.border    = GatyoRgb(150, 44, 44);
			p.text      = GatyoRgb(255, 240, 234);
			p.muted     = GatyoRgb(232, 178, 164);
			p.secondary = GatyoRgb(251, 176, 90);
			p.off       = GatyoRgb(74, 36, 36);
			break;
	}
	p.accent = GatyoRgb(uiAccent);
	p.hover = GatyoAlpha(p.accent, 120 / 255.0f);
	return p;
}

// ---------------------------------------------------------------------------
// Animation time. Frozen when animations are off: flow, transitions and page
// fades stay still.
// ---------------------------------------------------------------------------
float GatyoAnimTime() {
	static float accumulated = 0.0f;
	static int lastFrame = -1;
	int frame = ImGui::GetFrameCount();
	if (frame != lastFrame) {
		lastFrame = frame;
		if (uiAnimations) accumulated += ImGui::GetIO().DeltaTime * uiAnimSpeed;
	}
	return accumulated;
}

// 0..1 progress of a transition that started at `start` (ImGui time).
float GatyoTransition(double start, float duration = 0.22f) {
	if (!uiAnimations) return 1.0f;
	float t = (float)(ImGui::GetTime() - start) / (duration / ImMax(uiAnimSpeed, 0.05f));
	t = ImSaturate(t);
	return 1.0f - (1.0f - t) * (1.0f - t);
}

// ---------------------------------------------------------------------------
// Shared palette: flow (A -> B -> A, scrolling) or rainbow. The watermark,
// the module list, the ESP, tracers and damage numbers use it.
// ---------------------------------------------------------------------------
static float GatyoFlowLength() {
	return 260.0f * ImMax(scaleGlobal, 0.25f);
}

ImVec4 GatyoFlowAt(float x, float y, float alpha = 1.0f) {
	float phase = (x + y * 0.35f) / GatyoFlowLength() + GatyoAnimTime() * flowSpeed * 0.35f;
	float t = fmodf(phase, 2.0f);
	if (t < 0.0f) t += 2.0f;
	if (t > 1.0f) t = 2.0f - t;
	t = t * t * (3.0f - 2.0f * t);
	return GatyoAlpha(GatyoMix(GatyoRgb(flowColorA), GatyoRgb(flowColorB), t), alpha);
}

ImVec4 GatyoRainbowAt(float x, float y, float alpha = 1.0f) {
	float hue = fmodf(GatyoAnimTime() * 0.12f * flowSpeed + (x + y * 0.35f) / (GatyoFlowLength() * 4.0f), 1.0f);
	if (hue < 0.0f) hue += 1.0f;
	ImVec4 c(0, 0, 0, alpha);
	ImGui::ColorConvertHSVtoRGB(hue, 0.62f, 1.0f, c.x, c.y, c.z);
	return c;
}

// Shared-palette color at a screen point.
ImVec4 GatyoVisualColor(ImVec2 pos, float alpha = 1.0f) {
	switch (visualColorMode) {
		case 1: return GatyoFlowAt(pos.x, pos.y, alpha);
		case 2: return GatyoRainbowAt(pos.x, pos.y, alpha);
		default: return GatyoAlpha(GatyoRgb(uiAccent), alpha);
	}
}

// Recolors the verts [start, end) by position, keeping each vertex's alpha.
// Serves live-gradient text and rectangles.
void GatyoShadeVerts(ImDrawList* draw_list, int start, int end, bool usePalette) {
	ImDrawVert* verts = draw_list->VtxBuffer.Data;
	for (int i = start; i < end; i++) {
		ImDrawVert& v = verts[i];
		float alpha = ((v.col >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f;
		ImVec4 c = usePalette ? GatyoVisualColor(v.pos, alpha) : GatyoFlowAt(v.pos.x, v.pos.y, alpha);
		v.col = GatyoU32(c);
	}
}

// Brand-gradient text (flow, independent of the module palette mode).
void GatyoFlowText(ImDrawList* draw_list, ImVec2 pos, const char* text, float fontSize, float alpha = 1.0f, bool shadow = true) {
	if (shadow) {
		ImVec4 s = GatyoAlpha(GatyoState::Shadow, 0.55f * alpha);
		draw_list->AddText(nullptr, fontSize, ImVec2(pos.x + 1.5f, pos.y + 1.5f), GatyoU32(s), text);
	}
	int start = draw_list->VtxBuffer.Size;
	draw_list->AddText(nullptr, fontSize, pos, GatyoU32(ImVec4(1, 1, 1, alpha)), text);
	GatyoShadeVerts(draw_list, start, draw_list->VtxBuffer.Size, false);
}

// Line with a gradient between two colors (ImGui only paints single-color
// lines, so it is split into segments).
void GatyoGradientLine(ImDrawList* draw_list, ImVec2 a, ImVec2 b, ImVec4 colA, ImVec4 colB, float thickness, int segments = 12) {
	for (int i = 0; i < segments; i++) {
		float t0 = (float)i / segments;
		float t1 = (float)(i + 1) / segments;
		ImVec2 p0(a.x + (b.x - a.x) * t0, a.y + (b.y - a.y) * t0);
		ImVec2 p1(a.x + (b.x - a.x) * t1, a.y + (b.y - a.y) * t1);
		draw_list->AddLine(p0, p1, GatyoU32(GatyoMix(colA, colB, (t0 + t1) * 0.5f)), thickness);
	}
}

// Corner radius of the HUD/menu panels (Appearance setting).
static inline float GatyoHudRounding() {
	return uiRounding * ImMax(scaleGlobal, 0.5f);
}

// Soft shadow under a panel (if enabled in Appearance).
void GatyoPanelShadow(ImDrawList* draw_list, ImVec2 min, ImVec2 max, float alpha = 1.0f) {
	if (!uiHudShadow) return;
	float r = GatyoHudRounding();
	float s = ImMax(scaleGlobal, 0.5f);
	for (int i = 1; i <= 3; i++) {
		float grow = 2.0f * s * i;
		draw_list->AddRectFilled(ImVec2(min.x - grow * 0.5f, min.y + grow * 0.5f), ImVec2(max.x + grow * 0.5f, max.y + grow),
		                         GatyoU32(GatyoAlpha(GatyoState::Shadow, 0.10f * alpha)), r + grow);
	}
}

// ---------------------------------------------------------------------------
// ImGui style. Applied every frame; sizes follow the upstream base style and
// only the rounding is applied here (the resolution scale is the upstream's).
// ---------------------------------------------------------------------------
static float g_appliedRounding = -1.0f;

void GatyoApplyTheme() {
	ImGuiStyle& style = ImGui::GetStyle();

	if (uiRounding != g_appliedRounding) {
		float r = uiRounding * ImMax(scaleGlobal, 0.5f);
		style.WindowRounding = style.ChildRounding = style.PopupRounding = r;
		style.FrameRounding = style.GrabRounding = style.TabRounding = r * 0.6f;
		style.ScrollbarRounding = r;
		g_appliedRounding = uiRounding;
	}

	GatyoPalette p = GatyoGetPalette();
	float glass = ImClamp(uiGlassOpacity, 0.2f, 1.0f);
	ImVec4* c = style.Colors;

	c[ImGuiCol_Text]                  = p.text;
	c[ImGuiCol_TextDisabled]          = GatyoAlpha(p.muted, 0.7f);
	c[ImGuiCol_WindowBg]              = GatyoAlpha(p.bg, glass);
	c[ImGuiCol_ChildBg]               = GatyoAlpha(p.panel, glass * 0.25f);
	c[ImGuiCol_PopupBg]               = GatyoAlpha(p.panel, 0.97f);
	c[ImGuiCol_Border]                = GatyoAlpha(p.border, 0.95f);
	c[ImGuiCol_BorderShadow]          = ImVec4(0, 0, 0, 0);
	ImVec4 frame = GatyoMix(p.panel, p.border, p.light ? 0.15f : 0.22f);
	c[ImGuiCol_FrameBg]               = GatyoAlpha(frame, 0.95f);
	c[ImGuiCol_FrameBgHovered]        = p.hover;
	c[ImGuiCol_FrameBgActive]         = GatyoAlpha(p.accent, 0.55f);
	c[ImGuiCol_TitleBg]               = GatyoAlpha(p.bg, ImMin(1.0f, glass + 0.1f));
	c[ImGuiCol_TitleBgActive]         = GatyoAlpha(p.panel, ImMin(1.0f, glass + 0.1f));
	c[ImGuiCol_TitleBgCollapsed]      = GatyoAlpha(p.bg, glass * 0.6f);
	c[ImGuiCol_MenuBarBg]             = GatyoAlpha(p.panel, glass);
	c[ImGuiCol_ScrollbarBg]           = GatyoAlpha(p.bg, 0.25f);
	c[ImGuiCol_ScrollbarGrab]         = GatyoAlpha(p.off, 0.9f);
	c[ImGuiCol_ScrollbarGrabHovered]  = p.hover;
	c[ImGuiCol_ScrollbarGrabActive]   = p.accent;
	c[ImGuiCol_CheckMark]             = p.accent;
	c[ImGuiCol_SliderGrab]            = p.accent;
	c[ImGuiCol_SliderGrabActive]      = p.secondary;
	c[ImGuiCol_Button]                = GatyoAlpha(frame, 0.95f);
	c[ImGuiCol_ButtonHovered]         = p.hover;
	c[ImGuiCol_ButtonActive]          = GatyoAlpha(p.accent, 0.85f);
	c[ImGuiCol_Header]                = GatyoAlpha(p.accent, 0.35f);
	c[ImGuiCol_HeaderHovered]         = p.hover;
	c[ImGuiCol_HeaderActive]          = GatyoAlpha(p.accent, 0.70f);
	c[ImGuiCol_Separator]             = GatyoAlpha(p.border, 0.9f);
	c[ImGuiCol_SeparatorHovered]      = p.hover;
	c[ImGuiCol_SeparatorActive]       = p.accent;
	c[ImGuiCol_ResizeGrip]            = GatyoAlpha(p.accent, 0.25f);
	c[ImGuiCol_ResizeGripHovered]     = p.hover;
	c[ImGuiCol_ResizeGripActive]      = p.accent;
	c[ImGuiCol_Tab]                   = GatyoAlpha(frame, 0.75f);
	c[ImGuiCol_TabHovered]            = p.hover;
	c[ImGuiCol_TabActive]             = GatyoAlpha(p.accent, 0.80f);
	c[ImGuiCol_TabUnfocused]          = GatyoAlpha(p.panel, 0.45f);
	c[ImGuiCol_TabUnfocusedActive]    = GatyoAlpha(p.accent, 0.55f);
	c[ImGuiCol_PlotLines]             = p.accent;
	c[ImGuiCol_PlotLinesHovered]      = p.secondary;
	c[ImGuiCol_PlotHistogram]         = p.accent;
	c[ImGuiCol_PlotHistogramHovered]  = p.secondary;
	c[ImGuiCol_TableHeaderBg]         = GatyoAlpha(p.panel, 0.9f);
	c[ImGuiCol_TableBorderStrong]     = GatyoAlpha(p.border, 0.9f);
	c[ImGuiCol_TableBorderLight]      = GatyoAlpha(p.border, 0.45f);
	c[ImGuiCol_TableRowBg]            = ImVec4(0, 0, 0, 0);
	c[ImGuiCol_TableRowBgAlt]         = GatyoAlpha(p.panel, 0.25f);
	c[ImGuiCol_TextSelectedBg]        = GatyoAlpha(p.accent, 0.35f);
	c[ImGuiCol_DragDropTarget]        = p.secondary;
	c[ImGuiCol_NavHighlight]          = p.accent;
	c[ImGuiCol_NavWindowingHighlight] = GatyoAlpha(p.accent, 0.7f);
	c[ImGuiCol_NavWindowingDimBg]     = GatyoAlpha(p.bg, 0.4f);
	c[ImGuiCol_ModalWindowDimBg]      = GatyoAlpha(p.bg, 0.55f);
}
