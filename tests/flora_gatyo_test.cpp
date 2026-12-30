// Host math tests for the FLORA polar profiles (no game dependencies).
#include "../apollon-adapter/gatyo-aura/flora_gatyo.h"
#include <cstdio>
#include <cmath>
#include <vector>
using namespace FloraMath;
static int fails = 0, oks = 0;
#define CHECK(c, msg) do { if (c) { ++oks; } else { ++fails; std::printf("FAIL: %s\n", msg); } } while (0)

static int peaks(const std::vector<float>& r) {
    int n = (int)r.size(), c = 0;
    for (int i = 0; i < n; i++) {
        float p = r[(i + n - 1) % n], q = r[(i + 1) % n];
        if (r[i] > p && r[i] >= q) c++;
    }
    return c;
}
template <typename F> static std::vector<float> sample(F f, int N = 20000) {
    std::vector<float> v(N);
    for (int i = 0; i < N; i++) v[i] = f(2.0f * kPi * i / N);
    return v;
}

int main() {
    Params d;   // defaults
    // 1) Defaults y recuento de pétalos
    CHECK(peaks(sample([&](float t){ return RSunflower(t, d); })) == 2 * d.sunK, "Sunflower defaults: 2k peaks");
    CHECK(peaks(sample([&](float t){ return RMimosa(t, d); })) == 2 * d.mimM, "Mimosa defaults: 2m picos");
    CHECK(peaks(sample([&](float t){ return RLotus(t, d); })) == d.lotK, "Lotus defaults: k picos");
    CHECK(peaks(sample([&](float t){ return ROrchid(t, d); })) <= d.orcN + d.orcM, "Orchid defaults: <= n+m");
    // 2) Limites inferiores y superiores de cada parametro (sin NaN, en [0,1])
    for (int k : {1, 2, 16}) for (float rho : {0.01f, 0.5f, 1.0f}) for (float c : {-0.99f * rho, 0.0f, 0.99f}) {
        Params p = d; p.sunK = k; p.sunRho = rho; p.sunC = c; Params s = Sanitize(p);
        auto v = sample([&](float t){ return RSunflower(t, s); }, 4000);
        bool fin = true, inr = true; for (float x : v) { fin &= std::isfinite(x); inr &= (x >= 0 && x <= 1); }
        CHECK(fin && inr, "Sunflower limites: finito y en [0,1]");
        CHECK(peaks(v) == 2 * s.sunK || rho < 0.02f, "Sunflower limites: 2k peaks");
    }
    for (int m : {1, 2, 8}) for (float s : {0.05f, 1.0f, 5.0f}) {
        Params p = d; p.mimM = m; p.mimS = s;
        auto v = sample([&](float t){ return RMimosa(t, Sanitize(p)); }, 4000);
        bool inr = true; for (float x : v) inr &= (x >= 0 && x <= 1 && std::isfinite(x));
        CHECK(inr && peaks(v) == 2 * m, "Mimosa limites: 2m picos, en [0,1]");
    }
    for (int k : {1, 2, 16}) for (float s : {0.05f, 1.0f, 5.0f}) {
        Params p = d; p.lotK = k; p.lotS = s;
        auto v = sample([&](float t){ return RLotus(t, Sanitize(p)); }, 4000);
        bool inr = true; for (float x : v) inr &= (x >= 0 && x <= 1 && std::isfinite(x));
        CHECK(inr && peaks(v) == k, "Lotus limites: k picos, en [0,1]");
    }
    for (int n : {2, 3, 16}) for (float lam : {0.01f, 1.0f}) {
        Params p = d; p.orcN = n; p.orcM = n - 1; p.orcLam = lam;
        auto v = sample([&](float t){ return ROrchid(t, Sanitize(p)); }, 4000);
        bool inr = true; for (float x : v) inr &= (x >= 0 && x <= 1 && std::isfinite(x));
        CHECK(inr, "Orchid limites: radio no negativo (lam<=1)");
    }
    // 3) Parametros invalidos: el saneado los lleva al dominio, sin NaN
    Params bad; bad.sunK = -5; bad.sunRho = 0.0f; bad.sunC = 1.0f; bad.mimM = 0; bad.mimS = 0.0f;
    bad.lotK = 0; bad.lotS = -2; bad.orcN = 1; bad.orcM = 9; bad.orcLam = 7.0f;
    Params s = Sanitize(bad);
    CHECK(s.sunK >= 1 && s.sunRho > 0 && s.sunC < 1 && s.sunC > -s.sunRho, "sanitize Sunflower");
    CHECK(s.mimM >= 1 && s.mimS > 0 && s.lotK >= 1 && s.lotS > 0, "sanitize Mimosa/Lotus");
    CHECK(s.orcN > s.orcM && s.orcM >= 1 && s.orcLam > 0 && s.orcLam <= 1, "sanitize Orchid");
    Params nanp; nanp.sunRho = NAN; nanp.sunC = NAN; nanp.mimS = INFINITY; nanp.orcLam = NAN;
    Params sn = Sanitize(nanp);
    CHECK(std::isfinite(sn.sunRho) && std::isfinite(sn.sunC) && std::isfinite(sn.mimS) && std::isfinite(sn.orcLam), "NaN/inf sanitized");
    // 4) Pesos: finitos, en [piso,1], sin division por cero, para cualquier entrada
    bool wok = true;
    for (Kind kd : {Kind::Sunflower, Kind::Mimosa, Kind::Lotus, Kind::Orchid}) {
        for (float e = -400.0f; e <= 400.0f; e += 0.5f) {
            float w = Weight(kd, e, d);
            wok &= std::isfinite(w) && w >= WeightFloor(kd) - 1e-6f && w <= 1.0f + 1e-6f;
        }
        wok &= std::isfinite(Weight(kd, NAN, d)) && std::isfinite(Weight(kd, INFINITY, d));
    }
    CHECK(wok, "weights finite and in [floor,1] for all inputs");
    // 5) Determinismo
    bool det = true;
    for (float e = 0; e < 180; e += 3.7f) det &= Weight(Kind::Mimosa, e, d) == Weight(Kind::Mimosa, e, d);
    CHECK(det, "determinism");
    // 6) Perfiles distintos entre si (ninguno produce el mismo comportamiento)
    auto diff = [&](Kind a, Kind b) {
        float mx = 0; for (float e = 0; e <= 180; e += 1.0f) mx = std::max(mx, std::fabs(Weight(a, e, d) - Weight(b, e, d)));
        return mx; };
    const Kind K[4] = {Kind::Sunflower, Kind::Mimosa, Kind::Lotus, Kind::Orchid};
    for (int i = 0; i < 4; i++) for (int j = i + 1; j < 4; j++)
        CHECK(diff(K[i], K[j]) > 0.05f, "perfiles distintos (diferencia > 0.05)");
    // 7) Comparacion con las formulas matematicas (valores de referencia)
    float th = 0.7f;
    float ref_mim = std::pow(std::max(0.0f, 1.0f - std::fabs(std::sin(3.0f * th))), 1.2f);
    CHECK(std::fabs(RMimosa(th, d) - ref_mim) < 1e-5f, "Mimosa coincide con la formula");
    float ref_lot = std::pow(0.5f * (1.0f - std::cos(8.0f * th)), 1.0f);
    CHECK(std::fabs(RLotus(th, d) - ref_lot) < 1e-5f, "Lotus coincide con la formula");
    float x = std::cos(0.5f * 8.0f * th); x *= x;
    float ref_sun = 0.15f + 0.85f * (x * x + 0.6f * (1 - x) * (1 - x));
    CHECK(std::fabs(RSunflower(th, d) - ref_sun) < 1e-5f, "Sunflower coincide con la formula");
    CHECK(std::fabs(ROrchid(th, d) - (1 + std::sin(3 * th) * std::cos(2 * th)) / 2) < 1e-5f, "Orchid coincide con la formula (lam=1)");

    std::printf("C++ tests: %d OK, %d FAILURES\n", oks, fails);
    return fails ? 1 : 0;
}
