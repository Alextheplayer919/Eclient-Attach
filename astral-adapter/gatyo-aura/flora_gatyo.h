#pragma once
// FLORA: polar profiles used as weighting of the rotation step.
// Pure C++ (no game dependencies). All functions are deterministic and finite.
// Domains:
//   Sunflower: k>=1, rho in (0,1], -rho < c < 1
//   Mimosa:    m>=1, s>0
//   Lotus:     k>=1, s>0
//   Orchid:    n>m>=1, 0 < lam <= 1
#include <cmath>
#include <algorithm>

namespace FloraMath {

constexpr float kPi = 3.14159265358979323846f;

enum class Kind { Sunflower = 0, Mimosa = 1, Lotus = 2, Orchid = 3 };

struct Params {
    int   sunK = 8;      float sunC = 0.15f;  float sunRho = 0.6f;
    int   mimM = 3;      float mimS = 1.2f;
    int   lotK = 8;      float lotS = 1.0f;
    int   orcN = 3;      int   orcM = 2;      float orcLam = 1.0f;
};

inline float Finite(float x, float fallback) { return std::isfinite(x) ? x : fallback; }
inline float Clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Parameter sanitizing: every value lands inside its domain. Never returns NaN or out-of-range.
inline Params Sanitize(Params p) {
    Params d;
    p.sunK = std::clamp(p.sunK, 1, 16);
    p.sunRho = Clampf(Finite(p.sunRho, d.sunRho), 0.01f, 1.0f);
    p.sunC = Clampf(Finite(p.sunC, d.sunC), -p.sunRho + 0.001f, 0.99f);
    p.mimM = std::clamp(p.mimM, 1, 8);
    p.mimS = Clampf(Finite(p.mimS, d.mimS), 0.05f, 5.0f);
    p.lotK = std::clamp(p.lotK, 1, 16);
    p.lotS = Clampf(Finite(p.lotS, d.lotS), 0.05f, 5.0f);
    p.orcN = std::clamp(p.orcN, 2, 16);
    p.orcM = std::clamp(p.orcM, 1, p.orcN - 1);
    p.orcLam = Clampf(Finite(p.orcLam, d.orcLam), 0.01f, 1.0f);
    return p;
}

// Radial profiles normalized to [0,1] (max = 1). th in radians.
inline float RSunflower(float th, const Params& p) {
    float x = std::cos(0.5f * p.sunK * th); x *= x;                       // x = cos^2(k th / 2)
    float g = x * x + p.sunRho * (1.0f - x) * (1.0f - x);
    return Clampf(p.sunC + (1.0f - p.sunC) * g, 0.0f, 1.0f);
}
inline float RMimosa(float th, const Params& p) {
    float h = std::max(0.0f, 1.0f - std::fabs(std::sin(p.mimM * th)));
    return Clampf(std::pow(h, p.mimS), 0.0f, 1.0f);
}
inline float RLotus(float th, const Params& p) {
    float h = 0.5f * (1.0f - std::cos(p.lotK * th));                       // (1-cos)/2 >= 0
    return Clampf(std::pow(h, p.lotS), 0.0f, 1.0f);
}
inline float ROrchid(float th, const Params& p) {
    float f = std::sin(p.orcN * th) * std::cos(p.orcM * th);
    return Clampf((1.0f + p.orcLam * f) / (1.0f + p.orcLam), 0.0f, 1.0f);  // lam <= 1: >= 0
}

// Per-profile weighting floor: never slowed below this value.
inline float WeightFloor(Kind k) {
    switch (k) {
        case Kind::Sunflower: return 0.35f;
        case Kind::Mimosa:    return 0.25f;
        case Kind::Lotus:     return 0.50f;
        case Kind::Orchid:    return 0.30f;
    }
    return 0.35f;
}

// Step weight in [floor, 1]. errDeg: magnitude of the angular step/error in degrees (0..180).
// It maps to theta = 2 * errDeg/180 * pi, so the profile turns twice over 0..180.
inline float Weight(Kind kind, float errDeg, const Params& raw) {
    Params p = Sanitize(raw);
    float e = Clampf(Finite(errDeg, 0.0f), 0.0f, 180.0f);
    float th = 2.0f * e / 180.0f * kPi;
    float R = 0.0f;
    switch (kind) {
        case Kind::Sunflower: R = RSunflower(th, p); break;
        case Kind::Mimosa:    R = RMimosa(th, p);    break;
        case Kind::Lotus:     R = RLotus(th, p);     break;
        case Kind::Orchid:    R = ROrchid(th, p);    break;
    }
    float w0 = WeightFloor(kind);
    return Clampf(w0 + (1.0f - w0) * R, w0, 1.0f);
}

}  // namespace FloraMath
