#pragma once
// Astral config system, vendored from the Nibiru tree (config_validation_gatyo.h
// and the cfg / apply / store machinery of variables.h) and trimmed to the keys
// this client implements. Same design: one JSON document, defaults captured at
// startup, apply/store symmetrical, parse-before-apply so a broken file never
// applies half a config. Persisted to /data/data/<pkg>/xal/astral-config.json
// (the gameplay config keeps its own Astral-compatible file).
#include <string>
#include <vector>
#include <fstream>
#include <system_error>
#include <algorithm>
// ---------------------------------------------------------------------------
// config_validation_gatyo.h, verbatim.
// ---------------------------------------------------------------------------
#include <cmath>
#include <limits>

namespace GatyoConfig {
using Json = json;

inline bool compatible(const Json& value, const Json& model) {
	if (model.is_boolean()) return value.is_boolean();
	if (model.is_number_integer()) {
		return value.is_number_integer() && value.get<double>() >= std::numeric_limits<int>::min() &&
		       value.get<double>() <= std::numeric_limits<int>::max();
	}
	if (model.is_number()) return value.is_number() && std::isfinite(value.get<double>()) &&
		std::abs(value.get<double>()) <= std::numeric_limits<float>::max();
	if (model.is_string()) return value.is_string();
	if (model.is_array()) {
		if (!value.is_array()) return false;
		if (!model.empty()) for (size_t i = 0; i < value.size(); ++i) {
			if (!compatible(value[i], model[std::min(i, model.size() - 1)])) return false;
		}
		return true;
	}
	if (model.is_object()) return value.is_object();
	return value.type() == model.type();
}

// Un JSON valido puede ser una lista, null o un documento de otra app.
// Validar antes de tocar variables evita aplicar media config y fallar luego.
inline bool parse(const std::string& text, const Json& defaults, Json& out) {
	out = Json::parse(text, nullptr, false);
	if (!out.is_object() || out.empty()) return false;
	bool recognized = false;
	for (auto it = out.begin(); it != out.end(); ++it) {
		auto model = defaults.find(it.key());
		if (model == defaults.end()) continue;
		if (!compatible(it.value(), *model)) return false;
		if (it.key() != "cfgVersion") recognized = true;
	}
	return recognized;
}
}

// ---------------------------------------------------------------------------
// The cfg globals. Types match the reference (float[3] colors, int theme, ...).
// ---------------------------------------------------------------------------
static int uiTheme = 7;                // 0 Gatyo, 1 Oscuro, 2 Claro, 3 Manual, 4 Medianoche, 5 Bosque, 6 AMOLED, 7 Astral
static float uiAccent[3] = {0.72f, 0.42f, 1.00f};   // astral violet by default
static float uiManualBg[3] = {16 / 255.f, 12 / 255.f, 28 / 255.f};
static float uiManualPanel[3] = {28 / 255.f, 22 / 255.f, 48 / 255.f};
static float uiManualBorder[3] = {76 / 255.f, 60 / 255.f, 128 / 255.f};
static float uiManualText[3] = {238 / 255.f, 232 / 255.f, 255 / 255.f};
static float uiManualMuted[3] = {170 / 255.f, 158 / 255.f, 208 / 255.f};
static float uiManualSecondary[3] = {150 / 255.f, 220 / 255.f, 255 / 255.f};
static float uiManualOff[3] = {52 / 255.f, 42 / 255.f, 84 / 255.f};
static float uiGlassOpacity = 0.92f;     // menu window opacity
static float uiAnimSpeed = 1.0f;
static bool uiHudShadow = true;          // shadow under panels
static float uiRounding = 10.0f;         // corner radius of menu panels, reference px
static bool uiAnimations = true;
static bool uiClassicLayout = false;    // false = Astral panel, true = Classic Board (floating dark-blue category windows)
static int visualColorMode = 1;          // 0 fixed accent, 1 flow, 2 rainbow
static float flowColorA[3] = {150 / 255.f, 220 / 255.f, 255 / 255.f};   // ice
static float flowColorB[3] = {0.72f, 0.42f, 1.00f};                     // astral violet
static float flowSpeed = 1.0f;
static std::vector<std::string> uiFavorites;   // module names pinned in the favorites strip

static json astralCfg;           // assembled by astralStoreConfig, consumed by astralApplyConfig
static json astralDefaultCfg;    // defaults captured at startup (reset reference)

static json colorToJson(const float* c) {
	return json::array({c[0], c[1], c[2]});
}

static void colorFromJson(const char* key, float* c) {
	if (!astralCfg.contains(key) || !astralCfg[key].is_array() || astralCfg[key].size() != 3) return;
	for (int i = 0; i < 3; i++) {
		if (astralCfg[key][i].is_number()) c[i] = ImClamp(astralCfg[key][i].get<float>(), 0.0f, 1.0f);
	}
}

// Dump all variables into `astralCfg` without touching disk.
static void astralStoreConfig() {
	astralCfg["cfgVersion"] = 1;
	astralCfg["uiTheme"] = uiTheme;
	astralCfg["uiAccent"] = colorToJson(uiAccent);
	astralCfg["uiManualBg"] = colorToJson(uiManualBg);
	astralCfg["uiManualPanel"] = colorToJson(uiManualPanel);
	astralCfg["uiManualBorder"] = colorToJson(uiManualBorder);
	astralCfg["uiManualText"] = colorToJson(uiManualText);
	astralCfg["uiManualMuted"] = colorToJson(uiManualMuted);
	astralCfg["uiManualSecondary"] = colorToJson(uiManualSecondary);
	astralCfg["uiManualOff"] = colorToJson(uiManualOff);
	astralCfg["uiGlassOpacity"] = uiGlassOpacity;
	astralCfg["uiAnimations"] = uiAnimations;
	astralCfg["uiClassicLayout"] = uiClassicLayout;
	astralCfg["uiAnimSpeed"] = uiAnimSpeed;
	astralCfg["uiHudShadow"] = uiHudShadow;
	astralCfg["uiRounding"] = uiRounding;
	astralCfg["visualColorMode"] = visualColorMode;
	astralCfg["flowColorA"] = colorToJson(flowColorA);
	astralCfg["flowColorB"] = colorToJson(flowColorB);
	astralCfg["flowSpeed"] = flowSpeed;
	astralCfg["uiFavorites"] = uiFavorites;
}

// Load `astralCfg` into the variables. Unknown values keep the current ones.
static void astralApplyConfig() {
	uiTheme = ImClamp(astralCfg.value("uiTheme", uiTheme), 0, 7);
	colorFromJson("uiAccent", uiAccent);
	colorFromJson("uiManualBg", uiManualBg);
	colorFromJson("uiManualPanel", uiManualPanel);
	colorFromJson("uiManualBorder", uiManualBorder);
	colorFromJson("uiManualText", uiManualText);
	colorFromJson("uiManualMuted", uiManualMuted);
	colorFromJson("uiManualSecondary", uiManualSecondary);
	colorFromJson("uiManualOff", uiManualOff);
	uiGlassOpacity = ImClamp(astralCfg.value("uiGlassOpacity", uiGlassOpacity), 0.2f, 1.0f);
	uiAnimations = astralCfg.value("uiAnimations", uiAnimations);
	uiClassicLayout = astralCfg.value("uiClassicLayout", uiClassicLayout);
	uiAnimSpeed = ImClamp(astralCfg.value("uiAnimSpeed", uiAnimSpeed), 0.25f, 3.0f);
	uiHudShadow = astralCfg.value("uiHudShadow", uiHudShadow);
	uiRounding = ImClamp(astralCfg.value("uiRounding", uiRounding), 0.0f, 32.0f);
	visualColorMode = ImClamp(astralCfg.value("visualColorMode", visualColorMode), 0, 2);
	colorFromJson("flowColorA", flowColorA);
	colorFromJson("flowColorB", flowColorB);
	flowSpeed = ImClamp(astralCfg.value("flowSpeed", flowSpeed), 0.1f, 5.0f);
	if (astralCfg.contains("uiFavorites") && astralCfg["uiFavorites"].is_array()) {
		uiFavorites.clear();
		for (const auto& entry : astralCfg["uiFavorites"]) {
			if (entry.is_string()) uiFavorites.push_back(entry.get<std::string>());
		}
	}
}

// Snapshot the defaults before the first load; used by Reset appearance.
static void astralCaptureDefaults() {
	astralStoreConfig();
	astralDefaultCfg = astralCfg;
}

static std::string astralConfigPath() {
	return std::string("/data/data/") + GameName + "/xal/astral-config.json";
}

// Read the file; on any failure keep the current (default) values.
static bool astralConfigLoad() {
	std::ifstream in(astralConfigPath());
	if (!in) return false;
	std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	json incoming;
	if (!GatyoConfig::parse(text, astralDefaultCfg, incoming)) return false;
	astralCfg = astralDefaultCfg;
	astralCfg.update(incoming);
	astralApplyConfig();
	return true;
}

static bool astralConfigSave() {
	astralStoreConfig();
	std::error_code dirError;
	fs::create_directories(std::string("/data/data/") + GameName + "/xal", dirError);
	std::ofstream out(astralConfigPath(), std::ios::trunc);
	if (!out) return false;
	out << astralCfg.dump(2);
	return true;
}

// Called once at startup (after GameName is known).
void astralConfigInit() {
	astralCaptureDefaults();
	astralConfigLoad();
}

// Autosave: call every frame with a cheap steady-clock check is the caller's
// job; this does the actual write.
// Reset every appearance key to the startup defaults.
static void astralConfigReset() {
	astralCfg = astralDefaultCfg;
	astralApplyConfig();
	astralConfigSave();
}
