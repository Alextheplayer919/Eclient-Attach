#pragma once
// Rotation algorithms adapted from user-provided gatoaurax_gatyo.h.
#include <algorithm>
#include <map>
#include <unordered_map>
#include <climits>
#include <cmath>
#include <cstdint>
#include <vector>
#include "flora_gatyo.h"
namespace eclient_gatyo_aura {
static const float kGaxRad2Deg = 57.295776f;
static const float kGaxPi = 3.14159265f;
static const float kGaxTau = 6.2831853f;
// Smooth-mode step scale and per-tick degrees-per-tick cap used by GaxAimLerp.
static const float kGaxSmoothScale = 0.6f;
static const float kGaxMaxDegTick = 30.0f;
// A swing is thrown only when the emitted rotation aims within this angle of
// the target's closest hitbox point (degrees).
static const float kGaxHitAngleDeg = 35.0f;
// Fast (direct) rotation engines: pin exactly below this error, gain turbo.
static const float kGaxFastLockDeg = 4.0f;
static const float kGaxFastTurbo = 1.0f;
static const float kGaxFrontXNum = 24.0f, kGaxFrontXMin = 0.8f, kGaxFrontXMax = 0.99f, kGaxFrontXCap = 0.995f;
// Cloud engine: lead ticks and the star's radius as a fraction of the hitbox width.
static const float kGaxCloudLead = 2.0f;
static const float kGaxStarFrac = 0.35f;
// Analytic prediction constants for the head-first V4 engine.
static const float kGaxGravity = -0.08f;
static const float kGaxKeepVel = 0.98f;

enum GaxRotation {
	GAX_ROT_NONE, GAX_ROT_SMOOTH, GAX_ROT_NEMESIS, GAX_ROT_STRAFE, GAX_ROT_VORTEX, GAX_ROT_FRONTSTRAFE,
	GAX_ROT_AIRHVH, GAX_ROT_ATOMIC, GAX_ROT_ALPHA, GAX_ROT_SCORE, GAX_ROT_LEGION, GAX_ROT_VALHALLA,
	GAX_ROT_BERSERK, GAX_ROT_RAGNAROK, GAX_ROT_FENRIR, GAX_ROT_ECLIPSE,
	GAX_ROT_PREDICT, GAX_ROT_PREDICT_EDGE,
	GAX_ROT_SNAP, GAX_ROT_CLOSEST, GAX_ROT_FRONTSX, GAX_ROT_ASTRAL, GAX_ROT_HUNTER, GAX_ROT_CLOUD,
	GAX_ROT_HEADFIRST, GAX_ROT_HEADFIRST_V2, GAX_ROT_HEADFIRST_V3, GAX_ROT_HEADFIRST_V4,
	GAX_ROT_HVHGOD,
	GAX_ROT_FLORA_SUNFLOWER, GAX_ROT_FLORA_MIMOSA, GAX_ROT_FLORA_LOTUS, GAX_ROT_FLORA_ORCHID, GAX_ROT_FLORA_AUTO,
	GAX_ROT_COUNT
};
static const char* const kGaxRotNames[GAX_ROT_COUNT] = {
	"None", "Smooth", "Nemesis", "Strafe", "Vortex", "FrontStrafe", "AirHvH Pro", "Atomic", "Alpha", "Score",
	"Legion", "Valhalla", "Berserk", "Ragnarok", "Fenrir", "Eclipse", "Predict", "PredictEdge",
	"Snap", "Closest", "FrontsX", "Astral", "Hunter", "Cloud",
	"HeadFirst", "HeadFirstV2", "HeadFirstV3", "HeadFirstV4", "HvHGod",
	"Flora Sunflower", "Flora Mimosa", "Flora Lotus", "Flora Orchid", "Flora Auto",
};

struct GaxV3 {
	float x, y, z;
};
struct GaxRot {
	float x, y;  // pitch, yaw
};
struct GaxBox {
	GaxV3 lower, upper;
};

// Fake player compatibility is supplied by the E-Client adapter below.
static bool GaxIsFake(Actor* a);
static bool FakePlayerIsNpc(Actor* actor);
static GaxV3 FakePlayerNpcStep();
static const GaxBox& FakePlayerNpcBox();
static const GaxBox& FakePlayerBox();

// ---------------------------------------------------------------------------
// Acceso a los componentes del actor
// ---------------------------------------------------------------------------
static bool GaxValid(Actor* a) {
	if (GaxIsFake(a)) return true;
	return a && a->getPosition() && (uintptr_t)a->getAABBDim() > 0x1000;
}

static GaxV3 GaxPos(Actor* a) {
	const vec3_t* p = a->getPosition();
	return {p->x, p->y, p->z};
}

static GaxV3 GaxVel(Actor* a) {
	if (FakePlayerIsNpc(a)) return FakePlayerNpcStep();
	const vec3_t* v = (const vec3_t*)((char*)a->getPosition() + 24);
	return {v->x, v->y, v->z};
}

static const GaxBox& GaxAABB(Actor* a) {
	if (GaxIsFake(a)) return FakePlayerBox();
	if (FakePlayerIsNpc(a)) return FakePlayerNpcBox();
	return *(const GaxBox*)((char*)a->getAABBDim() - 0x18);
}

static float GaxHeight(Actor* a) {
	if (GaxIsFake(a)) return 1.8f;
	return a->getAABBDim()->y;
}

static float GaxYaw(Actor* a) {
	vec2_t* rot = a->getRotation();
	return rot ? rot->y : 0.0f;
}

static const int kGaxPlayerType = 319;  // ActorType de jugador (319 = 0x13F)

// ---------------------------------------------------------------------------
// Teclas del original (W/A/S/D/espacio) desde el joystick y el salto
// ---------------------------------------------------------------------------
static const uint32_t kGaxKeyW = 0x57, kGaxKeyA = 0x41, kGaxKeyS = 0x53, kGaxKeyD = 0x44, kGaxKeySpace = 0x20;
static bool g_gaxKeyW, g_gaxKeyA, g_gaxKeyS, g_gaxKeyD, g_gaxKeySpace;

static void GaxUpdateKeys(LocalPlayer* lp) {
	g_gaxKeyW = g_gaxKeyA = g_gaxKeyS = g_gaxKeyD = false;
	float length = sqrtf(eclient_bypass_fly::g_moveInputX * eclient_bypass_fly::g_moveInputX + eclient_bypass_fly::g_moveInputZ * eclient_bypass_fly::g_moveInputZ);
	if (length > eclient_bypass_fly::g_moveDeadzone) {
		// relativo a la camara: adelante (-sin, cos) e izquierda (cos, sin)
		float yaw = GaxYaw(lp) / kGaxRad2Deg;
		float forward = (eclient_bypass_fly::g_moveInputX * -sinf(yaw) + eclient_bypass_fly::g_moveInputZ * cosf(yaw)) / length;
		float left = (eclient_bypass_fly::g_moveInputX * cosf(yaw) + eclient_bypass_fly::g_moveInputZ * sinf(yaw)) / length;
		g_gaxKeyW = forward > 0.38f;
		g_gaxKeyS = forward < -0.38f;
		g_gaxKeyA = left > 0.38f;
		g_gaxKeyD = left < -0.38f;
	}
	g_gaxKeySpace = GaxVel(lp).y > 0.2f;  // subiendo por un salto
}

static bool GaxKey(uint32_t vk) {
	switch (vk) {
		case kGaxKeyW: return g_gaxKeyW;
		case kGaxKeyA: return g_gaxKeyA;
		case kGaxKeyS: return g_gaxKeyS;
		case kGaxKeyD: return g_gaxKeyD;
		case kGaxKeySpace: return g_gaxKeySpace;
	}
	return false;
}

// Reloj de juego en segundos (el original lee el tiempo de ImGui).
static double GaxClock() {
	static const auto start = std::chrono::steady_clock::now();
	return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

// ---------------------------------------------------------------------------
// Contexto de los handlers (GatoAuraXRotCtx)
// ---------------------------------------------------------------------------
struct GaxRotCtx {
	float pred50, c158, c15C, c160, c164, c20C, c214, c120, c124;
	int c11C, c130;
	bool randomizeHit;
	GaxRot* rotOut;
	float* headYaw;
	float eclipseLead;
	// Predict / PredictEdge tunables: lead time = clamp(dist*leadScale,
	// leadMin, leadMax) * (1 + speed*speedScale); predictSmooth is the lerp.
	float leadScale, speedScale, leadMin, leadMax, predictSmooth;
	// Layer the predicted aim on top of whatever rotation the active mode
	// produced: predictBlend is how much of it replaces the mode's rotation
	// (0 = off, 1 = aim purely at the prediction), so every rotation can use it.
	// backshot pushes the aim along the target's escape direction while the
	// target is retreating, so the swing lands on their back.
	float predictBlend, backshot;
	// Size of the rotation's aim offset, as a multiplier. 1.0 is the original
	// behaviour; it scales how far the aim point sweeps around the target
	// (orbit radius, lateral offset, corner step) without touching the angular
	// speed, which stays on the GaxClock / tick multipliers.
	float rotScale;
	// Which part of the target hitbox to put the aim on. Reach (the default)
	// aims at the hitbox height nearest our own eye level — the point of the
	// box closest to the attacker's eye, which is how reach is actually measured
	// (eye to nearest hitbox point), so it wastes none of it. Vanilla leaves
	// the active mode's pitch untouched; Head and Feet pin the aim to the top
	// or bottom of the box. Horizontal aim always keeps whatever the mode produced.
	int aimSpot;
	// Global rotation-speed multiplier applied to every smoothing step
	// (1.0 = the engine's own rate).
	float rotSpeed;
	// Head-first engine tuning (V2/V3/V4). The engine sources do not carry
	// these upstream, so these are this port's own documented defaults.
	float hf2Smooth, hf2Speed, hf2Delay;
	float hf3Smooth, hf3Speed, hf3Delay;
	float hf4Smooth, hf4Speed, hf4Delay;
	// FLORA: polar profile parameters for the Smooth step weighting.
	float floraSunK, floraSunC, floraSunRho;
	float floraMimM, floraMimS;
	float floraLotK, floraLotS;
	float floraOrcN, floraOrcM, floraOrcLam;
	// Aim displacement clamp for the V4 engine (never lead past this).
	float aimLimit;
	// Delayed body yaw for the head-first engines; every other rotation
	// keeps it equal to the head's yaw.
	float* bodyYaw;
};

static float GaxSize(GaxRotCtx& c, float blocks) { return blocks * c.rotScale; }

static float GaxClampf(float v, float lo, float hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

// Loop-free wraps: a while-loop can spin forever on infinity, and NaN input
// silently corrupts the rotation. Both are clamped to a finite range here.
static float GaxWrapDeg(float a, float half) {
	if (!std::isfinite(a)) return 0.0f;
	float period = 2.0f * half;
	a = fmodf(a + half, period);
	if (a < 0.0f) a += period;
	return a - half;
}
static float GaxWrap180(float a) { return GaxWrapDeg(a, 180.0f); }
static float GaxWrap90(float p) { return GaxWrapDeg(p, 90.0f); }

static GaxV3 GaxNormalize(const GaxV3& v) {
	float len = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
	if (len < 0.0001f) return v;
	return {v.x / len, v.y / len, v.z / len};
}

static int& GaxTickCounter() {
	static int tick = 0;
	return tick;
}

// RotHeadYaw: yaw hacia el target suavizado desde el yaw actual (factor c120)
static float GaxHeadYaw(GaxRotCtx& c, LocalPlayer* lp, const GaxV3& targetPos, float yawActual) {
	GaxV3 l = GaxPos(lp);
	float targetYaw = -atan2f(targetPos.x - l.x, targetPos.z - l.z) * kGaxRad2Deg;
	targetYaw = GaxWrap180(targetYaw);
	float headYaw = yawActual + (targetYaw - yawActual) * c.c120;
	headYaw = GaxWrap180(headYaw);
	if (c.headYaw) *c.headYaw = headYaw;
	return headYaw;
}

// ---------------------------------------------------------------------------
// Alpha: recorre las 4 esquinas del hitbox predicho, cada 2 ticks
// ---------------------------------------------------------------------------
static void GaxAlpha(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 lpPos = GaxPos(lp);
	GaxV3 tPos = GaxPos(target), tVel = GaxVel(target);
	const GaxBox& box = GaxAABB(target);
	float t = c.pred50 / 50.0f;
	int counter = ++GaxTickCounter();
	int corner = (counter / 2) % 4;

	float tY = tPos.y, tZ = tPos.z;
	float predX = tPos.x + t * tVel.x;
	float predZ = tPos.z + t * tVel.z;
	float predY = tY + t * tVel.y;
	float height = box.upper.y - box.lower.y;
	float width = box.upper.x - box.lower.x;
	predY += height * 0.65f;
	float w38 = GaxSize(c, width * 0.38f);
	float h15 = GaxSize(c, height * 0.15f);

	GaxV3 n = GaxNormalize({predX - lpPos.x, predY - lpPos.y, predZ - lpPos.z});
	GaxV3 right = GaxNormalize({-n.z, 0.0f, n.x});
	float offX = w38 * right.x;
	float offZ = w38 * right.z;
	switch (corner) {
		case 0: predY += h15; predX -= offX; predZ -= offZ; break;
		case 1: predX += offX; predY += h15; predZ += offZ; break;
		case 2: predX += offX; predY -= h15; predZ += offZ; break;
		case 3: predY -= h15; predX -= offX; predZ -= offZ; break;
	}

	float dx = predX - lpPos.x, dy = predY - lpPos.y, dz = predZ - lpPos.z;
	float dist = (float)sqrt((double)dy * dy + (double)dx * dx + (double)dz * dz);
	float pitch = c.rotOut->x, yaw = c.rotOut->y;
	if (dist > 0.001f) {
		pitch = asinf(dy / dist) * -kGaxRad2Deg;
		yaw = -atan2f(dx, dz) * kGaxRad2Deg;
	}
	// el fold inferior de pitch suma 90 (literal del binario)
	pitch = GaxWrap90(pitch);
	yaw = GaxWrap180(yaw);
	*c.rotOut = {pitch, yaw};
	GaxHeadYaw(c, lp, {tPos.x, tY, tZ}, yaw);
}

// ---------------------------------------------------------------------------
// Smooth: lerp continuo por distancia, prediccion con velocidad relativa
// ---------------------------------------------------------------------------
static void GaxSmooth(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 lpPos = GaxPos(lp), lpVel = GaxVel(lp);
	GaxV3 tPos = GaxPos(target), tVel = GaxVel(target);
	float dist = (float)sqrt((double)(lpPos.y - tPos.y) * (lpPos.y - tPos.y) + (double)(lpPos.x - tPos.x) * (lpPos.x - tPos.x) +
	                         (double)(lpPos.z - tPos.z) * (lpPos.z - tPos.z));
	float k = dist * 0.15f;
	float predY = tPos.y + (tVel.y - lpVel.y) * k;
	float predX = tPos.x + (tVel.x - lpVel.x) * k;
	float predZ = tPos.z + (tVel.z - lpVel.z) * k;
	float aimY = predY + GaxHeight(target) * 0.75f;

	float dx = predX - lpPos.x, dy = aimY - lpPos.y, dz = predZ - lpPos.z;
	float dist2 = (float)sqrt((double)dy * dy + (double)dx * dx + (double)dz * dz);
	float pitch = c.rotOut->x, yaw = c.rotOut->y;
	if (dist2 > 0.001f) {
		pitch = asinf(dy / dist2) * -kGaxRad2Deg;
		yaw = -atan2f(dx, dz) * kGaxRad2Deg;
	}
	pitch = GaxWrap90(pitch);
	yaw = GaxWrap180(yaw);

	float dPitch = pitch - c.rotOut->x;
	float dYaw = yaw - c.rotOut->y;
	dYaw = GaxWrap180(dYaw);
	float f = 8.0f / (dist + 2.0f);
	float lerp = f <= 0.85f ? (f >= 0.4f ? f : 0.4f) : 0.85f;
	float newYaw = c.rotOut->y + lerp * dYaw;
	float newPitch = c.rotOut->x + lerp * dPitch;
	newPitch = GaxWrap90(newPitch);
	newYaw = GaxWrap180(newYaw);
	*c.rotOut = {newPitch, newYaw};
}

// Rotacion base + wrap + lerp hacia rotOut (cola de Nemesis, Vortex y similares)
static void GaxAimLerp(GaxRotCtx& c, float dx, float dy, float dz, float lerp) {
	// Smoothness (base scale) and the global rotation speed both scale the step,
	// capped at a fraction of a turn and at kGaxMaxDegTick degrees per tick.
	lerp = GaxClampf(lerp * kGaxSmoothScale * c.rotSpeed, 0.0f, 0.97f);
	float dist = (float)sqrt((double)dy * dy + (double)dx * dx + (double)dz * dz);
	float pitch = c.rotOut->x, yaw = c.rotOut->y;
	if (dist > 0.001f) {
		pitch = asinf(GaxClampf(dy / dist, -1.0f, 1.0f)) * -kGaxRad2Deg;
		yaw = -atan2f(dx, dz) * kGaxRad2Deg;
	}
	pitch = GaxWrap90(pitch);
	yaw = GaxWrap180(yaw);
	float curP = c.rotOut->x, curY = c.rotOut->y;
	float dYaw = GaxWrap180(yaw - curY);
	float dPit = pitch - curP;
	pitch = curP + GaxClampf(dPit * lerp, -kGaxMaxDegTick, kGaxMaxDegTick);
	yaw = curY + GaxClampf(dYaw * lerp, -kGaxMaxDegTick, kGaxMaxDegTick);
	pitch = GaxWrap90(pitch);
	yaw = GaxWrap180(yaw);
	*c.rotOut = {pitch, yaw};
}

// ---------------------------------------------------------------------------
// Nemesis: punto orbital lateral; la altura sale de las teclas, lerp 0.9
// ---------------------------------------------------------------------------
static void GaxNemesis(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 lpPos = GaxPos(lp);
	GaxV3 tPos = GaxPos(target), tVel = GaxVel(target);
	float t = c.pred50 / 50.0f;
	GaxV3 pred = {tPos.x + tVel.x * t, tPos.y + tVel.y * t, tPos.z + tVel.z * t};
	float h = GaxHeight(target);
	bool kW = GaxKey(kGaxKeyW), kS = GaxKey(kGaxKeyS), kA = GaxKey(kGaxKeyA), kD = GaxKey(kGaxKeyD), kSp = GaxKey(kGaxKeySpace);

	float dxp = pred.x - lpPos.x, dzp = pred.z - lpPos.z;
	float d = sqrtf(dxp * dxp + dzp * dzp);
	float px = 0.0f, pz = 0.0f;
	if (d > 0.001f) {
		px = -(dzp / d);
		pz = dxp / d;
	}
	float vOff = kS ? 0.1f : (kW ? (kSp ? 0.25f : 0.85f) : 0.5f);
	float aimY = vOff * h + pred.y;
	if (kA && !kD) {
		pred.x += px * GaxSize(c, 0.45f);
		pred.z += pz * GaxSize(c, 0.45f);
	} else if (!kA && kD) {
		pred.x -= px * GaxSize(c, 0.45f);
		pred.z -= pz * GaxSize(c, 0.45f);
	}
	if (kS && (kA || kD)) {
		float tf = (float)GaxClock();
		pred.x += sinf(tf * 25.0f) * GaxSize(c, 0.3f);
		pred.z += cosf(tf * 25.0f) * GaxSize(c, 0.3f);
		aimY += cosf(tf * 18.0f) * 0.2f;
	}
	GaxAimLerp(c, pred.x - lpPos.x, aimY - lpPos.y, pred.z - lpPos.z, 0.9f);
}

// ---------------------------------------------------------------------------
// Vortex: helice alrededor del target predicho (t = dist*0.15), lerp 0.8
// ---------------------------------------------------------------------------
static void GaxVortex(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 lpPos = GaxPos(lp);
	GaxV3 tPos = GaxPos(target), tVel = GaxVel(target);
	double d0 = (double)(lpPos.y - tPos.y) * (lpPos.y - tPos.y) + (double)(lpPos.x - tPos.x) * (lpPos.x - tPos.x) +
	            (double)(lpPos.z - tPos.z) * (lpPos.z - tPos.z);
	float tPred = (float)sqrt(d0) * 0.15f;
	const GaxBox& box = GaxAABB(target);
	float radiusBase = (box.upper.x - box.lower.x) * 0.5f;
	float h = GaxHeight(target);
	float ang = (float)GaxClock() * 16.0f;
	float radius = radiusBase * 1.3f * c.rotScale;
	float aimX = tPos.x + tVel.x * tPred;
	float aimY = tPos.y + tVel.y * tPred;
	float aimZ = tPos.z + tVel.z * tPred;
	float dx = aimX + cosf(ang) * radius - lpPos.x;
	float dy = aimY + h * 0.5f + sinf(ang * 0.5f) * (h * 0.3f) - lpPos.y;
	float dz = aimZ + sinf(ang) * radius - lpPos.z;
	GaxAimLerp(c, dx, dy, dz, 0.8f);
}

// ---------------------------------------------------------------------------
// FrontStrafe: 4 rutas por distancia (3.0), teclas y velocidad del target
// ---------------------------------------------------------------------------
static std::map<Actor*, float> g_gaxFsTargetYaw;

static void GaxFrontStrafe(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	if (!target->getRotation()) return;
	GaxV3 tPos = GaxPos(target), tVel = GaxVel(target), lPos = GaxPos(lp);
	float dx0 = tPos.x - lPos.x, dy0 = tPos.y - lPos.y, dz0 = tPos.z - lPos.z;
	double dy0sq = (double)dy0 * dy0;
	float dist3 = (float)sqrt(dy0sq + (double)dx0 * dx0 + (double)dz0 * dz0);
	float velx = tVel.x, vely = tVel.y, velz = tVel.z;
	float speed2D = sqrtf(velx * velx + velz * velz);

	float pitch = c.rotOut->x, yaw = c.rotOut->y;
	if (dist3 <= 3.0f) {
		if (GaxKey(kGaxKeyW) || GaxKey(kGaxKeyA) || GaxKey(kGaxKeyS) || GaxKey(kGaxKeyD) || speed2D <= 0.1f) {
			// ruta A: orbita temporal alrededor del target
			float ang = (float)GaxClock() * 3.0f;
			float r = GaxSize(c, c.c158);
			float dx = tPos.x + cosf(ang) * r - lPos.x;
			float dz = tPos.z + sinf(ang) * r - lPos.z;
			float d = (float)sqrt((double)dx * dx + dy0sq + (double)dz * dz);
			if (d > 0.001f) {
				pitch = asinf(dy0 / d) * -kGaxRad2Deg;
				yaw = -atan2f(dx, dz) * kGaxRad2Deg;
			}
		} else {
			// ruta B: 1 bloque delante del facing del target, suavizado por target
			auto it = g_gaxFsTargetYaw.find(target);
			float cur = GaxYaw(target);
			float prev = it != g_gaxFsTargetYaw.end() ? it->second : cur;
			float delta = cur - prev;
			delta = GaxWrap180(delta);
			float ang = (cur + delta * c.c160) * 0.0174532924f;
			float dx = tPos.x - sinf(ang) * c.rotScale - lPos.x;
			float dz = tPos.z + cosf(ang) * c.rotScale - lPos.z;
			float d = (float)sqrt((double)dx * dx + dy0sq + (double)dz * dz);
			if (d > 0.001f) {
				pitch = asinf(dy0 / d) * -kGaxRad2Deg;
				yaw = -atan2f(dx, dz) * kGaxRad2Deg;
			}
		}
	} else {
		float dxN = 0.0f, dyN = 0.0f, dzN = 0.0f;
		if (dist3 != 0.0f) {
			dyN = dy0 / dist3;
			dzN = dz0 / dist3;
			dxN = dx0 / dist3;
		}
		bool chase = false;
		if (speed2D > 0.1f && velx * dxN + vely * dyN + velz * dzN > 0.0f) {
			// ruta C: persecucion, adelante del target en su direccion de movimiento
			float tp = dist3 * 0.125f;
			float pX = tPos.x + velx * tp, pY = tPos.y + vely * tp, pZ = tPos.z + velz * tp;
			float speed3 = (float)sqrt((double)velx * velx + (double)vely * vely + (double)velz * velz);
			float dirX = 0.0f, dirY = 0.0f, dirZ = 0.0f;
			if (speed3 != 0.0f) {
				dirX = velx / speed3;
				dirY = vely / speed3;
				dirZ = velz / speed3;
			}
			float dy = pY + dirY * GaxSize(c, c.c15C) - lPos.y;
			float dx = pX + dirX * GaxSize(c, c.c15C) - lPos.x;
			float dz = pZ + dirZ * GaxSize(c, c.c15C) - lPos.z;
			float d = (float)sqrt((double)dy * dy + (double)dx * dx + (double)dz * dz);
			if (d > 0.001f) {
				pitch = asinf(dy / d) * -kGaxRad2Deg;
				yaw = -atan2f(dx, dz) * kGaxRad2Deg;
			}
			chase = true;
		}
		if (!chase) {
			// ruta D: directo a la posicion actual
			pitch = asinf(dy0 / dist3) * -kGaxRad2Deg;
			yaw = -atan2f(dx0, dz0) * kGaxRad2Deg;
		}
	}
	pitch = GaxWrap90(pitch);
	yaw = GaxWrap180(yaw);
	*c.rotOut = {pitch, yaw};
	// el original nunca limpia el mapa; aca se acota para no juntar punteros viejos
	if (g_gaxFsTargetYaw.size() > 64) g_gaxFsTargetYaw.clear();
	g_gaxFsTargetYaw[target] = GaxYaw(target);
}

// ---------------------------------------------------------------------------
// Historial del target (AirHvH Pro y Valhalla tienen uno cada uno)
// ---------------------------------------------------------------------------
struct GaxHistory {
	static const int kCap = 16, kMax = 10;
	GaxV3 pos[kCap];
	float yaw[kCap];
	int off = 0, cnt = 0;

	void Record(const GaxV3& p, float y) {
		int slot = (off + cnt) & (kCap - 1);
		pos[slot] = p;
		yaw[slot] = y;
		if (cnt < kMax) cnt++;
		else off = (off + 1) & (kCap - 1);
	}
	float YawAt(int i) const { return yaw[(off + i) & (kCap - 1)]; }
	const GaxV3& PosAt(int i) const { return pos[(off + i) & (kCap - 1)]; }
	const GaxV3& FromEnd(int k) const { return pos[(off - k + cnt) & (kCap - 1)]; }

	float YawVariance() const {
		if (cnt < 3) return 999.0f;
		float v[kMax];
		int n = 0;
		float sum = 0.0f;
		for (int i = 1; i < cnt; i++) {
			float d = YawAt(i) - YawAt(i - 1);
			if (d > 180.0f) d += -360.0f;
			if (-180.0f > d) d += 360.0f;
			v[n++] = d;
			sum += d;
		}
		float mean = sum / (float)n, var = 0.0f;
		for (int i = 0; i < n; i++) var += (v[i] - mean) * (v[i] - mean);
		return var / (float)n;
	}

	int ZigzagXZ() const {
		if (cnt < 4) return 0;
		int changes = 0;
		float prevSign = 0.0f;
		for (int i = 0; i + 2 < cnt; i++) {
			const GaxV3 &p0 = PosAt(i), &p1 = PosAt(i + 1), &p2 = PosAt(i + 2);
			float curv = (p2.x - 2.0f * p1.x + p0.x) + (p2.z - 2.0f * p1.z + p0.z);
			if (curv != 0.0f && prevSign != 0.0f && curv * prevSign < 0.0f) changes++;
			prevSign = curv > 0.0f ? 1.0f : -1.0f;
		}
		return changes;
	}

	float AccelVariance() const {
		if (cnt < 4) return 0.0f;
		float v[kMax];
		int n = 0;
		for (int i = 2; i < cnt; i++) {
			const GaxV3 &p0 = PosAt(i), &p1 = PosAt(i - 1), &p2 = PosAt(i - 2);
			float ax = p0.x - 2.0f * p1.x + p2.x, ay = p0.y - 2.0f * p1.y + p2.y, az = p0.z - 2.0f * p1.z + p2.z;
			v[n++] = (float)sqrt((double)ax * ax + (double)ay * ay + (double)az * az);
		}
		float sum = 0.0f;
		for (int i = 0; i < n; i++) sum += v[i];
		float mean = sum / (float)n, var = 0.0f;
		for (int i = 0; i < n; i++) var += (v[i] - mean) * (v[i] - mean);
		return var / (float)n;
	}

	// velocidad, aceleracion y jerk por diferencias finitas (o la velocidad del snapshot)
	void Derivatives(const GaxV3& snapVel, GaxV3& vel, GaxV3& acc, GaxV3& jerk) const {
		acc = {0, 0, 0};
		jerk = {0, 0, 0};
		if (cnt < 3) {
			vel = snapVel;
			return;
		}
		const GaxV3 &p1 = FromEnd(1), &p2 = FromEnd(2), &p3 = FromEnd(3);
		GaxV3 d21 = {p1.x - p2.x, p1.y - p2.y, p1.z - p2.z};
		GaxV3 d32 = {p2.x - p3.x, p2.y - p3.y, p2.z - p3.z};
		acc = {d21.x - d32.x, d21.y - d32.y, d21.z - d32.z};
		vel = d21;
		if (cnt >= 4) {
			const GaxV3& p4 = FromEnd(4);
			jerk = {acc.x - (d32.x - (p3.x - p4.x)), acc.y - (d32.y - (p3.y - p4.y)), acc.z - (d32.z - (p3.z - p4.z))};
		}
	}
};

// Maquina de estados compartida por AirHvH Pro y Valhalla: devuelve el
// estado y su factor, y deja la velocidad de extrapolacion en spd.
static int GaxPredictState(const GaxHistory& hist, float& yawDelta, const GaxV3& vel, const GaxV3& acc,
                           float c20C, float pred50, float& stateFactor, float& spd) {
	if (hist.cnt >= 2) {
		float d = hist.YawAt(hist.cnt - 1) - hist.YawAt(hist.cnt - 2);
		if (d > 180.0f) d += -360.0f;
		if (-180.0f > d) d += 360.0f;
		yawDelta = d;
	}
	int state = 0;
	stateFactor = 0.5f;
	if (fabsf(yawDelta) > 5.0f && hist.YawVariance() < 3.0f) {
		stateFactor = 0.9f;
		state = yawDelta <= 0.0f ? 1 : 0;
	}
	if (hist.ZigzagXZ() >= 3 && state == 0) {
		stateFactor = 0.8f;
		state = 3;
	}
	if (fabsf(vel.y) > sqrtf(vel.x * vel.x + vel.z * vel.z) * 0.7f) {
		stateFactor = 0.85f;
		state = 4 + (vel.y >= 0.0f ? 1 : 0);
	}
	if (hist.AccelVariance() > 2.0f) {
		stateFactor = 0.6f;
		state = 6;
	}
	float dlen = (float)sqrt((double)vel.y * vel.y + (double)vel.x * vel.x + (double)vel.z * vel.z);
	float speed = dlen * 0.5f * 2.0f + 3.0f;
	float alen = (float)sqrt((double)acc.y * acc.y + (double)acc.x * acc.x + (double)acc.z * acc.z);
	if (alen > 0.5f) speed *= 0.8f;
	switch (state) {
		case 0: speed *= 1.2f; break;
		case 3: speed *= 0.7f; break;
		case 4: case 5: speed *= 0.9f; break;
		case 6: speed *= 0.5f; break;
	}
	speed = stateFactor * c20C * speed + pred50 / 50.0f;
	spd = speed <= 1.0f ? 1.0f : (speed > 10.0f ? 10.0f : speed);
	return state;
}

// ---------------------------------------------------------------------------
// AirHvH Pro: historial + maquina de estados + extrapolacion con curva
// ---------------------------------------------------------------------------
static GaxHistory g_gaxAirHist;
static float g_gaxAirYawDelta = 0.0f;
static GaxV3 g_gaxAirLastTarget = {0, 0, 0};

static void GaxAirHvHPro(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	if (!target->getRotation()) return;
	GaxV3 tPos = GaxPos(target), tVelSnap = GaxVel(target);
	GaxV3 lPos = GaxPos(lp), lVel = GaxVel(lp);
	g_gaxAirHist.Record(tPos, GaxYaw(target));
	GaxV3 vel, acc, jerk;
	g_gaxAirHist.Derivatives(tVelSnap, vel, acc, jerk);
	float stateFactor, spd;
	int state = GaxPredictState(g_gaxAirHist, g_gaxAirYawDelta, vel, acc, c.c20C, c.pred50, stateFactor, spd);

	float s3 = spd * spd * spd;
	float aimX = tPos.x + spd * vel.x + s3 * (0.5f * acc.x + (1.0f / 6.0f) * jerk.x);
	float aimY = tPos.y + spd * vel.y + s3 * (0.5f * acc.y + (1.0f / 6.0f) * jerk.y);
	float aimZ = tPos.z + spd * vel.z + s3 * (0.5f * acc.z + (1.0f / 6.0f) * jerk.z);
	if (state == 1 || state == 2) {
		float ang = atan2f(aimZ - g_gaxAirLastTarget.z, aimX - g_gaxAirLastTarget.x) + (state == 1 ? 0.3f : -0.3f);
		aimX += cosf(ang) * GaxSize(c, 0.5f);
		aimZ += sinf(ang) * GaxSize(c, 0.5f);
	}
	aimY += 0.3f;  // Vertical Offset por defecto del modulo original

	float selfK = spd * 0.3f;
	float dx = aimX - (lPos.x + selfK * lVel.x);
	float dy = aimY - (lPos.y + selfK * lVel.y);
	float dz = aimZ - (lPos.z + selfK * lVel.z);
	float dist = (float)sqrt((double)dy * dy + (double)dx * dx + (double)dz * dz);
	float pitch = c.rotOut->x, yaw = c.rotOut->y;
	if (dist > 0.001f) {
		pitch = asinf(dy / dist) * -kGaxRad2Deg;
		yaw = -atan2f(dx, dz) * kGaxRad2Deg;
	}
	pitch = GaxWrap90(pitch);
	yaw = GaxWrap180(yaw);
	g_gaxAirLastTarget = tPos;
	*c.rotOut = {pitch, yaw};
	*c.headYaw = yaw;
}

// ---------------------------------------------------------------------------
// Atomic: la esquina mas cercana de las 8 del box trasladado t ticks
// ---------------------------------------------------------------------------
static void GaxAtomic(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 l = GaxPos(lp), ext = GaxVel(target);
	const GaxBox& b = GaxAABB(target);
	float t = c.pred50 / 50.0f;
	float ax = t * ext.x, ay = t * ext.y, az = t * ext.z;
	GaxV3 p1 = {b.lower.x + ax, b.lower.y + ay, b.lower.z + az};
	GaxV3 p2 = {b.upper.x + ax, b.upper.y + ay, b.upper.z + az};

	double dy1 = (double)(l.y - p1.y) * (l.y - p1.y), dx1 = (double)(l.x - p1.x) * (l.x - p1.x), dz1 = (double)(l.z - p1.z) * (l.z - p1.z);
	double dx2 = (double)(l.x - p2.x) * (l.x - p2.x), dy2 = (double)(l.y - p2.y) * (l.y - p2.y), dz2 = (double)(l.z - p2.z) * (l.z - p2.z);
	GaxV3 bestP = p1;
	float best = (float)sqrt(dx1 + dy1 + dz1);
	auto tryCorner = [&](double sq, GaxV3 p, bool update) {
		float cand = (float)sqrt(sq);
		if (best > cand) {
			bestP = p;
			if (update) best = cand;
		}
	};
	tryCorner(dx2 + dy1 + dz1, {p2.x, p1.y, p1.z}, true);
	tryCorner(dx1 + dy2 + dz1, {p1.x, p2.y, p1.z}, true);
	tryCorner(dx2 + dy2 + dz1, {p2.x, p2.y, p1.z}, true);
	tryCorner(dx1 + dy1 + dz2, {p1.x, p1.y, p2.z}, true);
	tryCorner(dx2 + dy1 + dz2, {p2.x, p1.y, p2.z}, true);
	tryCorner(dx1 + dy2 + dz2, {p1.x, p2.y, p2.z}, true);
	tryCorner(dx2 + dy2 + dz2, {p2.x, p2.y, p2.z}, false);  // el original no actualiza best en la ultima

	float dy = bestP.y - l.y, dx = bestP.x - l.x, dz = bestP.z - l.z;
	float d3 = (float)sqrt((double)dy * dy + (double)dx * dx + (double)dz * dz);
	float pitch = c.rotOut->x, yaw = c.rotOut->y;
	if (d3 > 0.001f) {
		pitch = asinf(dy / d3) * -kGaxRad2Deg;
		yaw = -atan2f(dx, dz) * kGaxRad2Deg;
	}
	pitch = GaxWrap90(pitch);
	yaw = GaxWrap180(yaw);
	*c.rotOut = {pitch, yaw};
	*c.headYaw = yaw;
}

// Cola de Score y Legion: rotacion directa, sin escribir si queda NaN
static void GaxStoreAim(GaxRot& rot, float dx, float dy, float dz, double dist) {
	float pitch = asinf(dy / (float)dist) * -kGaxRad2Deg;
	float yaw = -atan2f(dx, dz) * kGaxRad2Deg;
	if (!std::isfinite(pitch) || !std::isfinite(yaw)) return;
	pitch = GaxWrap90(pitch);
	yaw = GaxWrap180(yaw);
	rot = {pitch, yaw};
}

// ---------------------------------------------------------------------------
// Score: prediccion lineal con lead por distancia y las 4 esquinas horizontales
// ---------------------------------------------------------------------------
static int g_gaxScoreCounter = 0;

static void GaxScore(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 eye = GaxPos(lp), p = GaxPos(target), v = GaxVel(target);
	double d0 = sqrt((double)(eye.y - p.y) * (eye.y - p.y) + (double)(eye.x - p.x) * (eye.x - p.x) + (double)(eye.z - p.z) * (eye.z - p.z));
	float t = (float)d0 * 0.15f;
	float lead = 0.5f <= t ? t : 0.5f;
	if (!(t <= 4.5f)) lead = 4.5f;
	if (sqrtf(v.z * v.z + v.x * v.x) > 0.15f) lead *= 1.5f;
	const GaxBox& bb = GaxAABB(target);
	float x = v.x * lead + p.x;
	float z = v.z * lead + p.z;
	float yAim = (bb.upper.y - bb.lower.y) * 0.7f + (v.y * lead + p.y);
	float off = GaxSize(c, (bb.upper.x - bb.lower.x) * 0.4f);
	switch ((++g_gaxScoreCounter / 2) % 4) {
		case 0: z += off; x += off; break;
		case 1: x -= off; z += off; break;
		case 2: x -= off; z -= off; break;
		case 3: z -= off; x += off; break;
	}
	float dx = x - eye.x, dy = yAim - eye.y, dz = z - eye.z;
	GaxStoreAim(*c.rotOut, dx, dy, dz, sqrt((double)dx * dx + (double)dy * dy + (double)dz * dz));
}

// ---------------------------------------------------------------------------
// Legion: esquina mas cercana del box desplazado, -0.35 en Y y orbita de 0.15
// ---------------------------------------------------------------------------
static void GaxLegion(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 eye = GaxPos(lp), vel = GaxVel(target), tp = GaxPos(target);
	if (GaxIsFake(target) || target->getEntityTypeId() == kGaxPlayerType) tp.y -= 1.6f;  // Actor::getHumanPos
	double d0 = sqrt((double)(eye.y - tp.y) * (eye.y - tp.y) + (double)(eye.x - tp.x) * (eye.x - tp.x) + (double)(eye.z - tp.z) * (eye.z - tp.z));
	float k = (float)d0 * 0.1f + c.pred50 / 50.0f;
	const GaxBox& bb = GaxAABB(target);
	float lx = k * vel.x + bb.lower.x, ux = k * vel.x + bb.upper.x;
	float ly = k * vel.y + bb.lower.y, uy = k * vel.y + bb.upper.y;
	float lz = k * vel.z + bb.lower.z, uz = k * vel.z + bb.upper.z;
	double ayL = (double)(eye.y - ly) * (eye.y - ly), ayU = (double)(eye.y - uy) * (eye.y - uy);
	double bxL = (double)(eye.x - lx) * (eye.x - lx), bxU = (double)(eye.x - ux) * (eye.x - ux);
	double czL = (double)(eye.z - lz) * (eye.z - lz), czU = (double)(eye.z - uz) * (eye.z - uz);
	float bestX = lx, bestY = ly, bestZ = lz;
	float best = (float)sqrt((bxL + ayL) + czL);
	auto tryCorner = [&](double xy, double zz, float cx, float cy, float cz) {
		float d = (float)sqrt(xy + zz);
		if (best > d) {
			best = d;
			bestX = cx;
			bestY = cy;
			bestZ = cz;
		}
	};
	tryCorner(bxU + ayL, czL, ux, ly, lz);
	tryCorner(bxL + ayU, czL, lx, uy, lz);
	tryCorner(bxU + ayU, czL, ux, uy, lz);
	tryCorner(bxL + ayL, czU, lx, ly, uz);
	tryCorner(bxU + ayL, czU, ux, ly, uz);
	tryCorner(bxL + ayU, czU, lx, uy, uz);
	tryCorner(bxU + ayU, czU, ux, uy, uz);
	float ang = (float)GaxClock() * 30.0f;
	float dy = (bestY - 0.35f) - eye.y;
	float dx = (sinf(ang) * GaxSize(c, 0.15f) + bestX) - eye.x;
	float dz = (cosf(ang) * GaxSize(c, 0.15f) + bestZ) - eye.z;
	GaxStoreAim(*c.rotOut, dx, dy, dz, sqrt((double)dy * dy + (double)dx * dx + (double)dz * dz));
}

// ---------------------------------------------------------------------------
// Valhalla: combinacion de los handlers (historial, teclas, orbita, esquinas)
// ---------------------------------------------------------------------------
static GaxHistory g_gaxValHist;
static float g_gaxValYawDelta = 0.0f;
static GaxV3 g_gaxValLastTarget = {0, 0, 0};
static int g_gaxValTick = 0;

static void GaxValhalla(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	if (!target->getRotation()) return;
	GaxV3 lpPos = GaxPos(lp), lVel = GaxVel(lp);
	GaxV3 tPos = GaxPos(target), tVelSnap = GaxVel(target);
	g_gaxValHist.Record(tPos, GaxYaw(target));
	g_gaxValTick++;
	GaxV3 vel, acc, jerk;
	g_gaxValHist.Derivatives(tVelSnap, vel, acc, jerk);
	float stateFactor, spd;
	int state = GaxPredictState(g_gaxValHist, g_gaxValYawDelta, vel, acc, c.c20C, c.pred50, stateFactor, spd);

	float s3 = spd * spd * spd;
	float aimX = tPos.x + spd * vel.x + s3 * (0.5f * acc.x + (1.0f / 6.0f) * jerk.x);
	float aimY = tPos.y + spd * vel.y + s3 * (0.5f * acc.y + (1.0f / 6.0f) * jerk.y);
	float aimZ = tPos.z + spd * vel.z + s3 * (0.5f * acc.z + (1.0f / 6.0f) * jerk.z);
	const GaxBox& box = GaxAABB(target);
	float h = GaxHeight(target);
	float w = box.upper.x - box.lower.x;

	bool kW = GaxKey(kGaxKeyW), kS = GaxKey(kGaxKeyS), kA = GaxKey(kGaxKeyA), kD = GaxKey(kGaxKeyD), kSp = GaxKey(kGaxKeySpace);
	float vOff = kS ? 0.1f : (kW ? (kSp ? 0.25f : 0.85f) : 0.5f);
	aimY = vOff * h + aimY;
	if (kA != kD) {
		float dxp = aimX - lpPos.x, dzp = aimZ - lpPos.z;
		float d = sqrtf(dxp * dxp + dzp * dzp);
		if (d > 0.001f) {
			float sign = kA ? 1.0f : -1.0f;
			aimX += -(dzp / d) * GaxSize(c, 0.45f) * sign;
			aimZ += (dxp / d) * GaxSize(c, 0.45f) * sign;
		}
	}
	if (kS && (kA || kD)) {
		float tf = (float)GaxClock();
		aimX += sinf(tf * 25.0f) * GaxSize(c, 0.3f);
		aimZ += cosf(tf * 25.0f) * GaxSize(c, 0.3f);
		aimY += cosf(tf * 18.0f) * GaxSize(c, 0.2f);
	}
	if (state == 1 || state == 2) {
		float ang = atan2f(aimZ - g_gaxValLastTarget.z, aimX - g_gaxValLastTarget.x) + (state == 1 ? 0.3f : -0.3f);
		aimX += cosf(ang) * GaxSize(c, 0.5f);
		aimZ += sinf(ang) * GaxSize(c, 0.5f);
	}

	float dist2D = sqrtf((aimX - lpPos.x) * (aimX - lpPos.x) + (aimZ - lpPos.z) * (aimZ - lpPos.z));
	float orbitRadius = (dist2D > 3.0f ? w * 0.5f * 0.8f : w * 0.5f * 1.3f) * c.rotScale;
	float orbitSpeed = dist2D > 3.0f ? 12.0f : 16.0f;
	float orbitAng = (float)GaxClock() * orbitSpeed;
	aimX += cosf(orbitAng) * orbitRadius;
	aimZ += sinf(orbitAng) * orbitRadius;
	aimY += sinf(orbitAng * 0.5f) * GaxSize(c, h * 0.3f);

	float cornerOff = GaxSize(c, w * 0.38f);
	switch ((g_gaxValTick / 2) % 4) {
		case 0: aimX -= cornerOff; aimZ -= cornerOff; aimY += GaxSize(c, h * 0.15f); break;
		case 1: aimX += cornerOff; aimZ += cornerOff; aimY += GaxSize(c, h * 0.15f); break;
		case 2: aimX += cornerOff; aimZ += cornerOff; aimY -= GaxSize(c, h * 0.15f); break;
		case 3: aimX -= cornerOff; aimZ -= cornerOff; aimY -= GaxSize(c, h * 0.15f); break;
	}
	aimY += 0.3f;

	float selfK = spd * 0.3f;
	float dx = aimX - (lpPos.x + selfK * lVel.x);
	float dy = aimY - (lpPos.y + selfK * lVel.y);
	float dz = aimZ - (lpPos.z + selfK * lVel.z);
	float lerp = dist2D < 3.0f ? 0.9f : (dist2D > 6.0f ? 0.7f : 0.85f);
	GaxAimLerp(c, dx, dy, dz, lerp);
	g_gaxValLastTarget = tPos;
	*c.headYaw = c.rotOut->y;
}

// ---------------------------------------------------------------------------
// Berserk: persecucion agresiva con aim vertical y orbita por tick
// ---------------------------------------------------------------------------
static GaxHistory g_gaxBerHist;
static int g_gaxBerTick = 0;

static void GaxBerserk(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 lpPos = GaxPos(lp), lVel = GaxVel(lp);
	GaxV3 tPos = GaxPos(target), tVel = GaxVel(target);
	g_gaxBerHist.Record(tPos, 0.0f);
	g_gaxBerTick++;
	GaxV3 vel = tVel, acc = {0, 0, 0}, jerk;
	if (g_gaxBerHist.cnt >= 3) g_gaxBerHist.Derivatives(tVel, vel, acc, jerk);

	float dx0 = tPos.x - lpPos.x, dy0 = tPos.y - lpPos.y, dz0 = tPos.z - lpPos.z;
	float dist3 = (float)sqrt((double)dy0 * dy0 + (double)dx0 * dx0 + (double)dz0 * dz0);
	float speed = ImClamp(dist3 * 0.1f + c.pred50 / 50.0f, 1.0f, 8.0f);
	float aimX = tPos.x + vel.x * speed + 0.5f * acc.x * speed * speed;
	float aimY = tPos.y + vel.y * speed + 0.5f * acc.y * speed * speed;
	float aimZ = tPos.z + vel.z * speed + 0.5f * acc.z * speed * speed;
	const GaxBox& box = GaxAABB(target);
	float h = GaxHeight(target);
	float w = box.upper.x - box.lower.x;

	float yNorm = (aimY - lpPos.y) / (dist3 > 0.001f ? dist3 : 1.0f);
	if (yNorm > 0.3f) aimY += h * 0.2f;
	else if (yNorm < -0.3f) aimY -= h * 0.1f;
	if (dist3 > 6.0f) {
		float lead = dist3 * 0.15f;
		aimX += vel.x * lead;
		aimZ += vel.z * lead;
	}
	float orbitAng = (float)g_gaxBerTick * 0.35f;
	float orbitR = (dist3 < 4.0f ? w * 0.8f : w * 0.4f) * c.rotScale;
	aimX += cosf(orbitAng) * orbitR;
	aimZ += sinf(orbitAng) * orbitR;
	if (dist3 < 3.0f) {
		float off = GaxSize(c, w * 0.3f);
		switch (g_gaxBerTick % 4) {
			case 0: aimX -= off; aimZ -= off; break;
			case 1: aimX += off; aimZ += off; break;
			case 2: aimX += off; aimZ -= off; break;
			case 3: aimX -= off; aimZ += off; break;
		}
	}
	aimY += 0.3f;

	float dx = aimX - (lpPos.x + 0.2f * lVel.x);
	float dy = aimY - (lpPos.y + 0.2f * lVel.y);
	float dz = aimZ - (lpPos.z + 0.2f * lVel.z);
	float lerp = dist3 > 8.0f ? 0.6f : (dist3 > 4.0f ? 0.75f : 0.9f);
	GaxAimLerp(c, dx, dy, dz, lerp);
	*c.headYaw = c.rotOut->y;
}

// ---------------------------------------------------------------------------
// Ragnarok / Fenrir / Eclipse (counter-HvH): tracker con prediccion adaptativa
// ---------------------------------------------------------------------------

static void GaxWriteRot(GaxRotCtx& c, float dx, float dy, float dz) {
	float dist = (float)sqrt((double)dx * dx + (double)dy * dy + (double)dz * dz);
	if (dist <= 0.001f) return;
	float pitch = GaxWrap90(asinf(GaxClampf(dy / dist, -1.0f, 1.0f)) * -kGaxRad2Deg);
	float yaw = GaxWrap180(-atan2f(dx, dz) * kGaxRad2Deg);
	if (!std::isfinite(pitch) || !std::isfinite(yaw)) return;
	*c.rotOut = {pitch, yaw};
	if (c.headYaw) *c.headYaw = yaw;
}

struct GaxCounterTracker {
	Actor* lastActor = nullptr;
	int tick = 0;
	GaxV3 prevFeet = {0, 0, 0}, prevStep = {0, 0, 0}, velEma = {0, 0, 0}, accEma = {0, 0, 0};
	float prevBearing = 0.0f;
	bool hasPrev = false;
	float oscAxisX = 1.0f, oscAxisZ = 0.0f, flipPeriod = 0.0f;
	int lastFlipTick = -100;
	int flipTicks[8] = {-100, -100, -100, -100, -100, -100, -100, -100};
	int flipHead = 0;
	float lastHeading = 0.0f, turnRate = 0.0f;
	bool headingValid = false;

	void Reset(Actor* a) {
		*this = GaxCounterTracker();
		lastActor = a;
	}
	int RecentFlips() const {
		int n = 0;
		for (int i = 0; i < 8; i++) {
			if (tick - flipTicks[i] <= 26) n++;
		}
		return n;
	}
};

static GaxCounterTracker g_gaxTrRagnarok, g_gaxTrFenrir, g_gaxTrEclipse;

// Reconstruye el AABB en coordenadas de pies y predice el siguiente paso
static bool GaxUpdateAndPredict(GaxCounterTracker& tr, Actor* target, LocalPlayer* lp, GaxV3& outPredFeet, float& outW, float& outH, GaxV3& outEye) {
	if (tr.lastActor != target) tr.Reset(target);
	tr.tick++;
	outEye = GaxPos(lp);
	const GaxBox& bb = GaxAABB(target);
	outW = std::max(0.2f, bb.upper.x - bb.lower.x);
	outH = std::max(0.5f, bb.upper.y - bb.lower.y);
	GaxV3 feetNow = {(bb.lower.x + bb.upper.x) * 0.5f, bb.lower.y, (bb.lower.z + bb.upper.z) * 0.5f};
	GaxV3 svVel = GaxVel(target);

	GaxV3 step = svVel;
	if (tr.hasPrev) {
		GaxV3 dPos = {feetNow.x - tr.prevFeet.x, feetNow.y - tr.prevFeet.y, feetNow.z - tr.prevFeet.z};
		float svMag2 = svVel.x * svVel.x + svVel.y * svVel.y + svVel.z * svVel.z;
		float dpMag2 = dPos.x * dPos.x + dPos.y * dPos.y + dPos.z * dPos.z;
		if (svMag2 < 0.0001f && dpMag2 < 25.0f) step = dPos;
		if (dpMag2 > 36.0f) {
			// teleport o perla: reiniciar historial
			tr.Reset(target);
			tr.hasPrev = true;
			tr.prevFeet = feetNow;
			outPredFeet = feetNow;
			return true;
		}
	}
	float spH = sqrtf(step.x * step.x + step.z * step.z);
	float prevSpH = sqrtf(tr.prevStep.x * tr.prevStep.x + tr.prevStep.z * tr.prevStep.z);

	// 1) zigzag por eje propio 2D
	if (tr.hasPrev && spH > 0.03f && prevSpH > 0.03f) {
		float dot2D = step.x * tr.prevStep.x + step.z * tr.prevStep.z;
		if (dot2D < -0.25f * spH * prevSpH) {
			int iv = tr.tick - tr.lastFlipTick;
			if (iv >= 2 && iv <= 20) tr.flipPeriod = tr.flipPeriod <= 0.0f ? (float)iv : 0.4f * tr.flipPeriod + 0.6f * (float)iv;
			tr.lastFlipTick = tr.tick;
			tr.flipTicks[tr.flipHead & 7] = tr.tick;
			tr.flipHead++;
			float dvx = step.x - tr.prevStep.x, dvz = step.z - tr.prevStep.z;
			float dvm = sqrtf(dvx * dvx + dvz * dvz);
			if (dvm > 0.01f) {
				tr.oscAxisX = dvx / dvm;
				tr.oscAxisZ = dvz / dvm;
			}
		}
	}

	// 2) EMA de velocidad/aceleracion y giro (CTRV)
	GaxV3 oldVel = tr.velEma;
	tr.velEma = {oldVel.x + 0.72f * (step.x - oldVel.x), oldVel.y + 0.72f * (step.y - oldVel.y), oldVel.z + 0.72f * (step.z - oldVel.z)};
	tr.accEma.x = GaxClampf(tr.accEma.x * 0.45f + 0.55f * (tr.velEma.x - oldVel.x), -0.25f, 0.25f);
	tr.accEma.y = GaxClampf(tr.accEma.y * 0.45f + 0.55f * (tr.velEma.y - oldVel.y), -0.25f, 0.25f);
	tr.accEma.z = GaxClampf(tr.accEma.z * 0.45f + 0.55f * (tr.velEma.z - oldVel.z), -0.25f, 0.25f);
	if (spH > 0.03f) {
		float heading = atan2f(step.z, step.x);
		if (tr.headingValid) {
			float dh = heading - tr.lastHeading;
			while (dh > kGaxPi) dh -= 2.0f * kGaxPi;
			while (dh < -kGaxPi) dh += 2.0f * kGaxPi;
			tr.turnRate = 0.45f * tr.turnRate + 0.55f * GaxClampf(dh, -0.6f, 0.6f);
		}
		tr.lastHeading = heading;
		tr.headingValid = true;
	} else {
		tr.turnRate *= 0.5f;
		tr.headingValid = false;
	}

	// 3) prediccion adaptativa
	float bearingNow = atan2f(outEye.z - feetNow.z, outEye.x - feetNow.x);
	float vxPred = step.x, vyPred, vzPred = step.z;
	if (spH > 0.40f && tr.hasPrev) {
		// cruce volando: el vector gira con el cambio de rumbo relativo
		float db = bearingNow - tr.prevBearing;
		vxPred = step.x * cosf(db) - step.z * sinf(db);
		vzPred = step.x * sinf(db) + step.z * cosf(db);
	} else if (tr.RecentFlips() >= 2 && tr.flipPeriod >= 2.0f && tr.flipPeriod <= 16.0f) {
		// zigzag sobre el eje propio con particion sub-tick
		float ox = tr.oscAxisX, oz = tr.oscAxisZ, tx = -oz, tz = ox;
		float vOsc = step.x * ox + step.z * oz;
		float vTan = tr.velEma.x * tx + tr.velEma.z * tz;
		float s = vOsc >= 0.0f ? 1.0f : -1.0f;
		float spdOsc = fabsf(vOsc);
		float phase = (float)(tr.tick - tr.lastFlipTick) + 1.0f;
		float lead = 1.5f, rem = lead, disp = 0.0f;
		while (rem > 1e-4f) {
			float dt = std::min(1.0f, rem);
			rem -= dt;
			if (phase + dt > tr.flipPeriod) {
				float tBefore = std::max(0.0f, tr.flipPeriod - phase);
				float tAfter = dt - tBefore;
				disp += s * spdOsc * tBefore - s * spdOsc * tAfter;
				s = -s;
				phase = tAfter;
			} else {
				disp += s * spdOsc * dt;
				phase += dt;
			}
		}
		vxPred = ox * disp + tx * vTan * lead;
		vzPred = oz * disp + tz * vTan * lead;
	} else if (spH > 0.03f && fabsf(tr.turnRate) > 0.02f) {
		// orbita (contra FrontStrafe / Vortex / Berserk)
		float heading = atan2f(tr.velEma.z, tr.velEma.x) + tr.turnRate;
		float sp = sqrtf(tr.velEma.x * tr.velEma.x + tr.velEma.z * tr.velEma.z);
		vxPred = cosf(heading) * sp;
		vzPred = sinf(heading) * sp;
	} else {
		vxPred = tr.velEma.x + 0.35f * tr.accEma.x;
		vzPred = tr.velEma.z + 0.35f * tr.accEma.z;
	}

	// 4) descenso alternado de BypassFly (vy = -4.2997 con vx = vz = 0)
	if (step.y < -2.2f && spH < 0.06f && tr.hasPrev) {
		vyPred = -0.1266f;
		vxPred = tr.prevStep.x;
		vzPred = tr.prevStep.z;
	} else {
		vyPred = step.y;
	}
	if (spH > 0.02f || fabsf(step.y) > 0.02f) tr.prevStep = step;
	tr.prevFeet = feetNow;
	tr.prevBearing = bearingNow;
	tr.hasPrev = true;
	outPredFeet = {feetNow.x + vxPred, feetNow.y + vyPred, feetNow.z + vzPred};
	return true;
}

static void GaxRagnarok(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 pred, eye;
	float w = 0.6f, h = 1.8f;
	if (!GaxUpdateAndPredict(g_gaxTrRagnarok, target, lp, pred, w, h, eye)) return;
	float hw = std::max(0.05f, w * 0.5f - 0.07f);
	float cx = GaxClampf(eye.x, pred.x - hw, pred.x + hw);
	float cz = GaxClampf(eye.z, pred.z - hw, pred.z + hw);
	float cy = GaxClampf(eye.y, pred.y + 0.25f, pred.y + h - 0.22f);
	// micro-oscilacion aperiodica (proporcion aurea) dentro del hitbox
	float phi = fmodf((float)g_gaxTrRagnarok.tick * 0.61803398875f, 1.0f) * 2.0f * kGaxPi;
	float dx0 = pred.x - eye.x, dz0 = pred.z - eye.z;
	float d2 = sqrtf(dx0 * dx0 + dz0 * dz0);
	float nx = d2 > 0.05f ? -dz0 / d2 : 1.0f;
	float nz = d2 > 0.05f ? dx0 / d2 : 0.0f;
	float ax = GaxClampf(cx + nx * sinf(phi) * GaxSize(c, 0.05f), pred.x - hw, pred.x + hw);
	float az = GaxClampf(cz + nz * sinf(phi) * GaxSize(c, 0.05f), pred.z - hw, pred.z + hw);
	float ay = GaxClampf(cy + cosf(phi) * GaxSize(c, 0.05f), pred.y + 0.20f, pred.y + h - 0.18f);
	GaxWriteRot(c, ax - eye.x, ay - eye.y, az - eye.z);
}

static void GaxFenrir(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 pred, eye;
	float w = 0.6f, h = 1.8f;
	if (!GaxUpdateAndPredict(g_gaxTrFenrir, target, lp, pred, w, h, eye)) return;
	float hw = std::max(0.05f, w * 0.5f - 0.05f);
	float vx = g_gaxTrFenrir.velEma.x, vz = g_gaxTrFenrir.velEma.z;
	float sp = sqrtf(vx * vx + vz * vz);
	float leadX = sp > 0.04f ? (vx / sp) * GaxSize(c, 0.09f) : 0.0f;
	float leadZ = sp > 0.04f ? (vz / sp) * GaxSize(c, 0.09f) : 0.0f;
	float ax = GaxClampf(GaxClampf(eye.x, pred.x - hw, pred.x + hw) + leadX, pred.x - hw, pred.x + hw);
	float az = GaxClampf(GaxClampf(eye.z, pred.z - hw, pred.z + hw) + leadZ, pred.z - hw, pred.z + hw);
	float ay = GaxClampf(eye.y, pred.y + 0.22f, pred.y + h - 0.20f);
	GaxWriteRot(c, ax - eye.x, ay - eye.y, az - eye.z);
}

// Eclipse: Ragnarok sin oscilacion con horizonte = ping/50 + adelanto. Gatyo
// no lee el ping, asi que es el caso "mundo local" del original (ping 0).
static void GaxEclipse(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 pred, eye;
	float w = 0.6f, h = 1.8f;
	if (!GaxUpdateAndPredict(g_gaxTrEclipse, target, lp, pred, w, h, eye)) return;
	const GaxCounterTracker& tr = g_gaxTrEclipse;
	bool fastZigzag = tr.RecentFlips() >= 3 && tr.flipPeriod > 0.0f && tr.flipPeriod <= 6.0f;
	if (!fastZigzag) {
		float extra = c.eclipseLead >= 0.0f ? c.eclipseLead : 1.0f;
		float k = GaxClampf(extra, 1.0f, 4.0f) - 1.0f;
		pred.x += tr.velEma.x * k;
		pred.y += tr.velEma.y * k;
		pred.z += tr.velEma.z * k;
	}
	float hw = std::max(0.05f, w * 0.5f - 0.07f);
	float ax = GaxClampf(eye.x, pred.x - hw, pred.x + hw);
	float az = GaxClampf(eye.z, pred.z - hw, pred.z + hw);
	float ay = GaxClampf(eye.y, pred.y + 0.25f, pred.y + h - 0.22f);
	GaxWriteRot(c, ax - eye.x, ay - eye.y, az - eye.z);
}

// ---------------------------------------------------------------------------
// Predict / PredictEdge: lead the target and aim where it will be.
//
// The lead time is driven by the two things the user can tune:
//   distance — a far target crosses more aim angle per tick, so the lead grows
//              with range (leadScale blocks of lead per block of distance);
//   speed    — a fast target needs proportionally more lead (speedScale).
//   lead = clamp(dist*leadScale, leadMin, leadMax) * (1 + speed*speedScale)
// The clamp keeps a lag spike or a sprinting player from throwing the aim
// across the map. The velocity is an EMA of the state-vector velocity so one
// noisy tick cannot jump the aim, and a >2-block-per-tick jump resets the
// filter (teleport / pearl / respawn).
//
// Two independent knobs sit on top of that:
//   predictBlend — how much of the final rotation is taken from the predicted
//                  aim point instead of the active rotation's own output, so the
//                  predictor works with every rotation rather than only with
//                  the two Predict modes (GaxPredictBlend).
//   backshot     — extra push along the target's escape direction, applied only
//                  while the target is moving away, so a retreating player is
//                  hit on the back instead of being aimed at where they were.
// ---------------------------------------------------------------------------
struct GaxPredictTracker {
	Actor* lastActor = nullptr;
	GaxV3 prevPos = {0, 0, 0};
	GaxV3 smoothVel = {0, 0, 0};
	bool hasPrev = false;
};
static GaxPredictTracker g_gaxPredict;

static void GaxPredictReset() { g_gaxPredict = GaxPredictTracker{}; }

// Smoothed target velocity (blocks/tick), the same filtered value the lead
// uses. Exposed so the backshot term cannot drift from the lead.
static GaxV3 GaxPredictVel() { return g_gaxPredict.smoothVel; }

static GaxV3 GaxPredictPos(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 pos = GaxPos(target), eye = GaxPos(lp), vel = GaxVel(target);
	if (g_gaxPredict.lastActor != target) g_gaxPredict = GaxPredictTracker{};
	if (g_gaxPredict.hasPrev) {
		float gx = pos.x - g_gaxPredict.prevPos.x, gy = pos.y - g_gaxPredict.prevPos.y, gz = pos.z - g_gaxPredict.prevPos.z;
		if (gx * gx + gy * gy + gz * gz > 4.0f) g_gaxPredict = GaxPredictTracker{};  // teleport / respawn
	}
	g_gaxPredict.lastActor = target;
	g_gaxPredict.smoothVel.x += 0.5f * (vel.x - g_gaxPredict.smoothVel.x);
	g_gaxPredict.smoothVel.y += 0.5f * (vel.y - g_gaxPredict.smoothVel.y);
	g_gaxPredict.smoothVel.z += 0.5f * (vel.z - g_gaxPredict.smoothVel.z);
	g_gaxPredict.prevPos = pos;
	g_gaxPredict.hasPrev = true;

	float dx = pos.x - eye.x, dy = pos.y - eye.y, dz = pos.z - eye.z;
	float dist = sqrtf(dx * dx + dy * dy + dz * dz);
	float speed = sqrtf(g_gaxPredict.smoothVel.x * g_gaxPredict.smoothVel.x + g_gaxPredict.smoothVel.z * g_gaxPredict.smoothVel.z);
	float lead = c.leadScale * dist;
	lead *= 1.0f + c.speedScale * speed;
	lead = GaxClampf(lead, c.leadMin, c.leadMax);
	return {pos.x + g_gaxPredict.smoothVel.x * lead, pos.y + g_gaxPredict.smoothVel.y * lead, pos.z + g_gaxPredict.smoothVel.z * lead};
}

// Aim point shared by the Predict / PredictEdge modes and by the blend below.
// edge=false aims at the predicted hitbox centre; edge=true clamps the eye
// position into the predicted box (near edge, maximum effective reach).
static GaxV3 GaxPredictAim(GaxRotCtx& c, Actor* target, LocalPlayer* lp, bool edge) {
	GaxV3 eye = GaxPos(lp);
	GaxV3 pred = GaxPredictPos(c, target, lp);
	const GaxBox& box = GaxAABB(target);
	// Backshot: a retreating target has its back to us. Push the aim along the
	// escape direction so the swing lands on the rear face of the hitbox rather
	// than falling short behind them. Only while they are actually moving away.
	if (c.backshot > 0.001f) {
		GaxV3 vel = GaxPredictVel();
		float sp = sqrtf(vel.x * vel.x + vel.z * vel.z);
		if (sp > 0.01f) {
			float wx = vel.x / sp, wz = vel.z / sp;
			float away = (pred.x - eye.x) * wx + (pred.z - eye.z) * wz;
			if (away > 0.0f) {
				float k = c.backshot * GaxClampf(sp * 0.25f, 0.0f, 2.0f);
				pred.x += wx * k;
				pred.z += wz * k;
			}
		}
	}
	if (edge) {
		float hw = (box.upper.x - box.lower.x) * 0.5f;
		float h = box.upper.y - box.lower.y;
		return {GaxClampf(eye.x, pred.x - hw, pred.x + hw),
		        GaxClampf(eye.y, pred.y, pred.y + h),
		        GaxClampf(eye.z, pred.z - hw, pred.z + hw)};
	}
	return {pred.x, pred.y + (box.upper.y - box.lower.y) * 0.5f, pred.z};
}

// Predict: aim at the centre of the predicted hitbox.
static void GaxPredict(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 eye = GaxPos(lp);
	GaxV3 aim = GaxPredictAim(c, target, lp, false);
	GaxAimLerp(c, aim.x - eye.x, aim.y - eye.y, aim.z - eye.z, c.predictSmooth);
	*c.headYaw = c.rotOut->y;
}

// PredictEdge: aim at the point of the predicted hitbox closest to the eye.
// Hitting the near edge maximises effective reach and keeps the crosshair on
// the target when it strafes across the view.
static void GaxPredictEdge(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 eye = GaxPos(lp);
	GaxV3 aim = GaxPredictAim(c, target, lp, true);
	GaxAimLerp(c, aim.x - eye.x, aim.y - eye.y, aim.z - eye.z, c.predictSmooth);
	*c.headYaw = c.rotOut->y;
}

// Layer the prediction on top of the rotation the active mode produced. This is
// what makes the predictor usable with every rotation instead of being a mode
// of its own: the mode keeps its own movement/aim behaviour, and predictBlend
// decides how much of the final rotation comes from the predicted aim point.
static void GaxPredictBlend(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	if (c.predictBlend <= 0.001f) return;
	GaxV3 eye = GaxPos(lp);
	GaxV3 aim = GaxPredictAim(c, target, lp, false);
	float dx = aim.x - eye.x, dy = aim.y - eye.y, dz = aim.z - eye.z;
	float dist = sqrtf(dx * dx + dy * dy + dz * dz);
	if (dist <= 0.001f) return;
	float pitch = GaxWrap90(asinf(GaxClampf(dy / dist, -1.0f, 1.0f)) * -kGaxRad2Deg);
	float yaw = GaxWrap180(-atan2f(dx, dz) * kGaxRad2Deg);
	if (!std::isfinite(pitch) || !std::isfinite(yaw)) return;
	float b = GaxClampf(c.predictBlend, 0.0f, 1.0f);
	float dYaw = GaxWrap180(yaw - c.rotOut->y);
	c.rotOut->x = GaxWrap90(c.rotOut->x + (pitch - c.rotOut->x) * b);
	c.rotOut->y = GaxWrap180(c.rotOut->y + dYaw * b);
	if (c.headYaw) *c.headYaw = c.rotOut->y;
}

static long long g_gaxTickSerial = 0;  // one increment per aura tick (engine continuity)


// ---------------------------------------------------------------------------
// Fast direct engines: no swaying. Snap and Closest aim directly; FrontsX and
// Astral chase the prediction with a smooth step from the current rotation.
// ---------------------------------------------------------------------------

// Angles (pitch, yaw) toward a vector; false when the vector is near zero.
static bool GaxAngleTo(float dx, float dy, float dz, float& pitch, float& yaw) {
	float dist = (float)sqrt((double)dx * dx + (double)dy * dy + (double)dz * dz);
	if (dist < 0.001f || !std::isfinite(dist)) return false;
	pitch = GaxWrap90(asinf(GaxClampf(dy / dist, -1.0f, 1.0f)) * -kGaxRad2Deg);
	yaw = GaxWrap180(-atan2f(dx, dz) * kGaxRad2Deg);
	return std::isfinite(pitch) && std::isfinite(yaw);
}

// Advance gain*rotSpeed of the error per tick, or pin when inside the lock cone.
static void GaxFastChase(GaxRotCtx& c, float wp, float wy, float gain, float cap = 0.97f) {
	GaxRot& cur = *c.rotOut;
	float g = GaxClampf(gain * kGaxFastTurbo * c.rotSpeed, 0.0f, cap);
	float dy = GaxWrap180(wy - cur.y);
	float dp = wp - cur.x;
	if (fabsf(dy) < kGaxFastLockDeg && fabsf(dp) < kGaxFastLockDeg) {
		cur = {GaxWrap90(wp), wy};
	} else {
		cur = {GaxClampf(cur.x + g * dp, -90.0f, 90.0f), GaxWrap180(cur.y + g * dy)};
	}
	if (c.headYaw) *c.headYaw = cur.y;
}

// Snap: chest (60% of the height), no prediction. The fastest one.
static void GaxSnap(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 e = GaxPos(lp), t = GaxPos(target);
	float h = GaxHeight(target);
	GaxWriteRot(c, t.x - e.x, t.y + h * 0.6f - e.y, t.z - e.z);
}

// Closest: the hitbox point closest to your eyes; chest when inside it.
static void GaxClosest(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 e = GaxPos(lp);
	const GaxBox& b = GaxAABB(target);
	float px = GaxClampf(e.x, b.lower.x, b.upper.x);
	float py = GaxClampf(e.y, b.lower.y, b.upper.y);
	float pz = GaxClampf(e.z, b.lower.z, b.upper.z);
	bool inside = px == e.x && py == e.y && pz == e.z;
	if (inside) {
		GaxV3 t = GaxPos(target);
		float h = GaxHeight(target);
		GaxWriteRot(c, t.x - e.x, t.y + h * 0.6f - e.y, t.z - e.z);
	} else {
		GaxWriteRot(c, px - e.x, py - e.y, pz - e.z);
	}
}

// FrontsX: prediction with lead (1 + dist*0.1)*1.2 ticks; step 0.8..0.99 by
// distance, per-tick cap 0.995.
static void GaxFrontsX(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 e = GaxPos(lp), t = GaxPos(target), v = GaxVel(target), ev = GaxVel(lp);
	float h = GaxHeight(target);
	float dist = (float)sqrt((double)(e.x - t.x) * (e.x - t.x) + (double)(e.y - t.y) * (e.y - t.y) + (double)(e.z - t.z) * (e.z - t.z));
	float tick = (1.0f + dist * 0.1f) * 1.2f;
	float ax = t.x + (v.x - ev.x) * tick;
	float ay = t.y + (v.y - ev.y) * tick + h * 0.5f + 0.3f;
	float az = t.z + (v.z - ev.z) * tick;
	float wp, wy;
	if (!GaxAngleTo(ax - e.x, ay - e.y, az - e.z, wp, wy)) return;
	GaxFastChase(c, wp, wy, GaxClampf(kGaxFrontXNum / (dist + 1.0f), kGaxFrontXMin, kGaxFrontXMax), kGaxFrontXCap);
}

// Astral: prediction with the same lead; step 0.97, very fast.
static void GaxAstral(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 e = GaxPos(lp), t = GaxPos(target), v = GaxVel(target), ev = GaxVel(lp);
	float h = GaxHeight(target);
	float dist = (float)sqrt((double)(e.x - t.x) * (e.x - t.x) + (double)(e.y - t.y) * (e.y - t.y) + (double)(e.z - t.z) * (e.z - t.z));
	float tick = (1.0f + dist * 0.1f) * 1.2f;
	float ax = t.x + (v.x - ev.x) * tick;
	float ay = t.y + (v.y - ev.y) * tick;
	float az = t.z + (v.z - ev.z) * tick;
	float wp, wy;
	if (!GaxAngleTo(ax - e.x, ay + h * 0.55f + 0.3f - e.y, az - e.z, wp, wy)) return;
	GaxFastChase(c, wp, wy, 0.97f);
}

// Hunter: predicts the target and shifts the aim point with your own movement
// keys (forward aims high, back aims low, jumping even higher, strafing slides
// the point sideways), then lerps with 0.88.
static void GaxHunter(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 lpPos = GaxPos(lp);
	GaxV3 tPos = GaxPos(target);
	GaxV3 tVel = GaxVel(target);
	const GaxBox& box = GaxAABB(target);
	float height = GaxHeight(target);
	float width = box.upper.x - box.lower.x;

	float predict = c.pred50 / 50.0f;
	float aimX = tPos.x + tVel.x * predict;
	float aimY = tPos.y + tVel.y * predict;
	float aimZ = tPos.z + tVel.z * predict;

	bool W = GaxKey(kGaxKeyW), A = GaxKey(kGaxKeyA), S = GaxKey(kGaxKeyS), D = GaxKey(kGaxKeyD);

	float heightOffset = 0.50f;
	if (W) heightOffset = 0.82f;
	if (S) heightOffset = 0.18f;
	if (W && GaxKey(kGaxKeySpace)) heightOffset = 0.95f;
	aimY += height * heightOffset;

	float dx = aimX - lpPos.x;
	float dz = aimZ - lpPos.z;
	float dist = sqrtf(dx * dx + dz * dz);
	if (dist > 0.001f) {
		float sideX = -dz / dist;
		float sideZ =  dx / dist;
		float sideOffset = GaxSize(c, width * 0.75f);
		if (A && !D) {
			aimX += sideX * sideOffset;
			aimZ += sideZ * sideOffset;
		} else if (D && !A) {
			aimX -= sideX * sideOffset;
			aimZ -= sideZ * sideOffset;
		}
		// Diagonals add a smaller extra offset.
		if (W && A) {
			aimX += sideX * GaxSize(c, sideOffset * 0.35f);
			aimZ += sideZ * GaxSize(c, sideOffset * 0.35f);
		} else if (W && D) {
			aimX -= sideX * GaxSize(c, sideOffset * 0.35f);
			aimZ -= sideZ * GaxSize(c, sideOffset * 0.35f);
		}
	}

	GaxAimLerp(c, aimX - lpPos.x, aimY - lpPos.y, aimZ - lpPos.z, 0.88f);
	if (c.headYaw) *c.headYaw = c.rotOut->y;
}

// ---------------------------------------------------------------------------
// Cloud: smoothed prediction with a lead, plus a slow spiral/circle/zigzag
// pattern drawn over the near face of the hitbox. The star radius is scaled
// by Orbit size; the turn rate is untouched.
// ---------------------------------------------------------------------------
struct GaxClTrack { GaxV3 last; GaxV3 vel; bool has = false; };
static std::unordered_map<uint64_t, GaxClTrack> g_gaxClTrack;
static void GaxCloud(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 lpPos = GaxPos(lp);
	const GaxBox& box = GaxAABB(target);
	GaxV3 cen = {(box.lower.x + box.upper.x) * 0.5f, (box.lower.y + box.upper.y) * 0.5f, (box.lower.z + box.upper.z) * 0.5f};
	const uint64_t key = (uint64_t)(uintptr_t)target;
	if (g_gaxClTrack.size() > 64) g_gaxClTrack.clear();
	GaxClTrack& tk = g_gaxClTrack[key];
	GaxV3 vel = {0.0f, 0.0f, 0.0f};
	if (tk.has) {
		vel = {GaxClampf(cen.x - tk.last.x, -1.0f, 1.0f), GaxClampf(cen.y - tk.last.y, -1.0f, 1.0f), GaxClampf(cen.z - tk.last.z, -1.0f, 1.0f)};
	}
	tk.last = cen; tk.vel = vel; tk.has = true;
	const float sx = vel.x * kGaxCloudLead, sy = vel.y * kGaxCloudLead, sz = vel.z * kGaxCloudLead;
	const GaxV3 lo = {box.lower.x + sx, box.lower.y + sy, box.lower.z + sz};
	const GaxV3 hi = {box.upper.x + sx, box.upper.y + sy, box.upper.z + sz};

	// hitbox point closest to the player
	GaxV3 near = {
		GaxClampf(lpPos.x, lo.x, hi.x),
		GaxClampf(lpPos.y, lo.y, hi.y),
		GaxClampf(lpPos.z, lo.z, hi.z),
	};

	// Combined pattern: spiral (radius rises and falls), circle (1.5 turns
	// per second) and zigzag (sways once per second).
	const float tw = (float)GaxClock();
	const float ang = tw * kGaxTau * 1.5f;
	const float amp = 0.55f + 0.45f * sinf(tw * kGaxTau * 0.5f);
	const float zig = 4.0f * fabsf(tw - floorf(tw + 0.5f)) - 1.0f;
	float ox = cosf(ang) * amp + zig * 0.5f;
	float oz = sinf(ang) * amp;
	float radius = GaxSize(c, (hi.x - lo.x) * kGaxStarFrac);

	GaxV3 aim = {
		GaxClampf(near.x + ox * radius, lo.x, hi.x),
		near.y,
		GaxClampf(near.z + oz * radius, lo.z, hi.z),
	};

	const float adx = aim.x - lpPos.x, ady = aim.y - lpPos.y, adz = aim.z - lpPos.z;
	const float adist = (float)sqrt((double)adx * adx + (double)ady * ady + (double)adz * adz);
	// Distance lerp: fast from far away, brakes on arrival.
	const float dlerp = GaxClampf(0.35f + adist * 0.12f, 0.35f, 0.95f);
	GaxAimLerp(c, adx, ady, adz, dlerp);
}

// ---------------------------------------------------------------------------
// HeadFirst: AABB-centre aim with optional prediction and movement compensation,
// then a head-first rotation: the head locks onto the target first; the body
// follows once the head is inside the lock threshold. The bedrock packet has no
// body pitch, so pitch is always the head's. V1 uses fixed smoothing; V2-V4 are
// successively stronger predictive engines (adaptive smoothing, confidence,
// pattern detection and a head-first controller with delayed body follow).
// ---------------------------------------------------------------------------
static float g_hf1HeadYaw = 0.0f, g_hf1HeadPitch = 0.0f, g_hf1BodyYaw = 0.0f;
static Actor* g_hf1Target = nullptr;
static bool g_hf1Seeded = false;

static void GaxHeadFirst(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 lpPos = GaxPos(lp);
	GaxV3 tPos = GaxPos(target);
	GaxV3 tVel = GaxVel(target);
	const GaxBox& box = GaxAABB(target);
	float height = GaxHeight(target);
	float width = box.upper.x - box.lower.x;

	// Centre aim: exact AABB centre as the base point; the box and the target
	// are validated first and fall back to the actor position otherwise.
	float cx = (box.lower.x + box.upper.x) * 0.5f;
	float cy = (box.lower.y + box.upper.y) * 0.5f;
	float cz = (box.lower.z + box.upper.z) * 0.5f;
	bool haveBox = std::isfinite(cx) && std::isfinite(cy) && std::isfinite(cz)
		&& std::isfinite(height) && height > 0.05f && std::isfinite(width) && width > 0.05f;
	float feetY = haveBox ? box.lower.y : tPos.y;
	float aimX = haveBox ? cx : tPos.x;
	float aimY = haveBox ? cy : tPos.y + height * 0.5f;
	float aimZ = haveBox ? cz : tPos.z;

	// Velocity prediction (c.pred50 is 50 ticks; clamped to 3 ticks of lead).
	float predict = GaxClampf((c.pred50 / 50.0f) * 1.0f, 0.0f, 3.0f);
	aimX += tVel.x * predict;
	float aimVelY = tVel.y * predict;
	aimZ += tVel.z * predict;

	bool W = GaxKey(kGaxKeyW), A = GaxKey(kGaxKeyA), S = GaxKey(kGaxKeyS), D = GaxKey(kGaxKeyD);
	(void)S;

	// Movement-aware vertical aiming measured from the feet (centre baseline
	// is never applied twice): forward high, back low, jumping even higher.
	float heightOffset = 0.50f;
	if (W) heightOffset = 0.82f;
	if (S) heightOffset = 0.18f;
	if (W && GaxKey(kGaxKeySpace)) heightOffset = 0.95f;
	aimY = feetY + height * heightOffset + aimVelY;

	// Strafing slides the point sideways; diagonals add a smaller extra.
	float dx = aimX - lpPos.x, dz = aimZ - lpPos.z;
	float dist = sqrtf(dx * dx + dz * dz);
	if (dist > 0.001f) {
		float sideX = -dz / dist;
		float sideZ =  dx / dist;
		float sideOffset = width * 0.75f;
		if (A && !D) {
			aimX += sideX * sideOffset;
			aimZ += sideZ * sideOffset;
		} else if (D && !A) {
			aimX -= sideX * sideOffset;
			aimZ -= sideZ * sideOffset;
		}
		if (W && A) {
			aimX += sideX * (sideOffset * 0.35f);
			aimZ += sideZ * (sideOffset * 0.35f);
		} else if (W && D) {
			aimX -= sideX * (sideOffset * 0.35f);
			aimZ -= sideZ * (sideOffset * 0.35f);
		}
	}

	float wantPitch = c.rotOut->x, wantYaw = c.rotOut->y;
	if (!GaxAngleTo(aimX - lpPos.x, aimY - lpPos.y, aimZ - lpPos.z, wantPitch, wantYaw)) return;

	if (!g_hf1Seeded || g_hf1Target != target || !std::isfinite(g_hf1HeadYaw) || !std::isfinite(g_hf1BodyYaw)) {
		g_hf1HeadYaw = std::isfinite(c.rotOut->y) ? c.rotOut->y : wantYaw;
		g_hf1HeadPitch = std::isfinite(c.rotOut->x) ? c.rotOut->x : wantPitch;
		g_hf1BodyYaw = g_hf1HeadYaw;
		g_hf1Target = target;
		g_hf1Seeded = true;
	}
	// Fixed smoothing for V1; head turns fast, body chases after the lock.
	float headLerp = GaxClampf(0.35f * c.rotSpeed, 0.05f, 0.95f);
	float bodyLerp = GaxClampf(0.15f * c.rotSpeed, 0.05f, 0.95f);
	float dYaw = GaxWrap180(wantYaw - g_hf1HeadYaw);
	float dPit = GaxClampf(wantPitch, -90.0f, 90.0f) - g_hf1HeadPitch;
	g_hf1HeadYaw = GaxWrap180(g_hf1HeadYaw + GaxClampf(dYaw * headLerp, -75.0f, 75.0f));
	g_hf1HeadPitch = GaxClampf(g_hf1HeadPitch + dPit * headLerp, -90.0f, 90.0f);
	if (fabsf(GaxWrap180(wantYaw - g_hf1HeadYaw)) <= 6.0f) {
		float bd = GaxWrap180(g_hf1HeadYaw - g_hf1BodyYaw);
		g_hf1BodyYaw = GaxWrap180(g_hf1BodyYaw + GaxClampf(bd * bodyLerp, -40.0f, 40.0f));
	}

	*c.rotOut = {g_hf1HeadPitch, g_hf1HeadYaw};
	if (c.bodyYaw) *c.bodyYaw = g_hf1BodyYaw;
	if (c.headYaw) *c.headYaw = g_hf1HeadYaw;
}

// ---------------------------------------------------------------------------
// HeadFirstV2: the V1 pipeline hardened with a speed-capped unified smoother
// and adaptive behaviour; optional per-target acceleration term and a
// direction-change surge.
// ---------------------------------------------------------------------------
struct GaxHf2Track {
	GaxV3 velPrev{0.0f, 0.0f, 0.0f}, dir{0.0f, 0.0f, 0.0f};
	bool hasDir = false;
	float dirBoost = 0.0f;  // 1.0 right after a direction change, decays each tick
	int lockTicks = 0;
	long long serial = -1;  // last tick seen (acceleration continuity)
};
static std::unordered_map<uintptr_t, GaxHf2Track> g_gaxHf2;
static float g_hf2HeadYaw = 0.0f, g_hf2HeadPitch = 0.0f, g_hf2BodyYaw = 0.0f;
static Actor* g_hf2Target = nullptr;
static bool g_hf2Seeded = false;

static void GaxHeadFirstV2(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 lpPos = GaxPos(lp);
	GaxV3 tPos = GaxPos(target);
	GaxV3 tVel = GaxVel(target);
	const GaxBox& box = GaxAABB(target);
	float height = GaxHeight(target);
	float width = box.upper.x - box.lower.x;

	float cx = (box.lower.x + box.upper.x) * 0.5f;
	float cy = (box.lower.y + box.upper.y) * 0.5f;
	float cz = (box.lower.z + box.upper.z) * 0.5f;
	bool haveBox = std::isfinite(cx) && std::isfinite(cy) && std::isfinite(cz)
		&& std::isfinite(height) && height > 0.05f && std::isfinite(width) && width > 0.05f;
	float feetY = haveBox ? box.lower.y : tPos.y;
	float aimX = haveBox ? cx : tPos.x;
	float aimY = haveBox ? cy : tPos.y + height * 0.5f;
	float aimZ = haveBox ? cz : tPos.z;

	GaxHf2Track& tr = g_gaxHf2[(uintptr_t)target];
	if (g_gaxHf2.size() > 48) g_gaxHf2.clear();
	float tSpeed = sqrtf(tVel.x * tVel.x + tVel.y * tVel.y + tVel.z * tVel.z);
	bool moving = tSpeed > 0.05f;
	float predict = 0.0f;
	if (moving) {
		predict = GaxClampf((c.pred50 / 50.0f) * 0.5f, 0.0f, 3.0f);
		aimX += tVel.x * predict;
		aimZ += tVel.z * predict;
	}
	if (predict > 0.0f && tr.serial == g_gaxTickSerial - 1) {
		GaxV3 accel{tVel.x - tr.velPrev.x, tVel.y - tr.velPrev.y, tVel.z - tr.velPrev.z};
		aimX += accel.x * 0.5f * predict * predict;
		aimY += accel.y * 0.5f * predict * predict;
		aimZ += accel.z * 0.5f * predict * predict;
	}
	if (tSpeed > 0.1f) {
		GaxV3 dir{tVel.x / tSpeed, tVel.y / tSpeed, tVel.z / tSpeed};
		if (tr.hasDir && (dir.x * tr.dir.x + dir.y * tr.dir.y + dir.z * tr.dir.z) < 0.55f) tr.dirBoost = 1.0f;
		tr.dir = dir;
		tr.hasDir = true;
	}
	tr.dirBoost *= 0.8f;
	tr.velPrev = tVel;
	tr.serial = g_gaxTickSerial;
	float velY = moving ? tVel.y * predict * 0.5f : 0.0f;

	bool W = GaxKey(kGaxKeyW), A = GaxKey(kGaxKeyA), S = GaxKey(kGaxKeyS), D = GaxKey(kGaxKeyD);
	(void)S;
	float heightOffset = 0.50f;
	if (W) heightOffset = 0.82f;
	if (S) heightOffset = 0.18f;
	if (W && GaxKey(kGaxKeySpace)) heightOffset = 0.95f;
	aimY = feetY + height * heightOffset + velY;
	if (haveBox) {
		float dx = aimX - lpPos.x, dz = aimZ - lpPos.z;
		float dist = sqrtf(dx * dx + dz * dz);
		if (dist > 0.001f) {
			float sideX = -dz / dist;
			float sideZ =  dx / dist;
			float sideOffset = width * 0.75f;
			if (A && !D) {
				aimX += sideX * sideOffset;
				aimZ += sideZ * sideOffset;
			} else if (D && !A) {
				aimX -= sideX * sideOffset;
				aimZ -= sideZ * sideOffset;
			}
			if (W && A) {
				aimX += sideX * (sideOffset * 0.35f);
				aimZ += sideZ * (sideOffset * 0.35f);
			} else if (W && D) {
				aimX -= sideX * (sideOffset * 0.35f);
				aimZ -= sideZ * (sideOffset * 0.35f);
			}
		}
	}

	float wantPitch = c.rotOut->x, wantYaw = c.rotOut->y;
	float aimDist = sqrtf((aimX - lpPos.x) * (aimX - lpPos.x) + (aimY - lpPos.y) * (aimY - lpPos.y) + (aimZ - lpPos.z) * (aimZ - lpPos.z));
	if (!GaxAngleTo(aimX - lpPos.x, aimY - lpPos.y, aimZ - lpPos.z, wantPitch, wantYaw)) return;

	if (!g_hf2Seeded || g_hf2Target != target || !std::isfinite(g_hf2HeadYaw) || !std::isfinite(g_hf2BodyYaw)) {
		g_hf2HeadYaw = std::isfinite(c.rotOut->y) ? c.rotOut->y : wantYaw;
		g_hf2HeadPitch = std::isfinite(c.rotOut->x) ? c.rotOut->x : wantPitch;
		g_hf2BodyYaw = g_hf2HeadYaw;
		g_hf2Target = target;
		g_hf2Seeded = true;
	}
	float errYaw = GaxWrap180(wantYaw - g_hf2HeadYaw);
	float errPit = GaxClampf(wantPitch, -90.0f, 90.0f) - g_hf2HeadPitch;
	float err = std::max(fabsf(errYaw), fabsf(errPit));
	float headLerp = GaxClampf(c.hf2Smooth * c.rotSpeed, 0.05f, 0.95f);
	float cap = std::max(c.hf2Speed, 10.0f);
	if (aimDist < 3.0f) { headLerp *= 0.8f; cap *= 0.85f; }        // close: fine adjustments
	else if (aimDist > 10.0f) { headLerp *= 1.15f; cap *= 1.4f; }  // far: cover ground
	headLerp *= GaxClampf(1.0f + tSpeed * 0.06f, 1.0f, 1.4f);       // moving target: responsive
	headLerp *= 1.0f + 0.4f * GaxClampf(tr.dirBoost, 0.0f, 1.0f);   // direction change: surge
	if (err < 2.0f) headLerp *= 0.85f;                             // small error: fine tuning
	if (err > 70.0f) cap = std::max(cap, c.hf2Speed * 1.6f);       // large error: decisive
	headLerp = GaxClampf(headLerp, 0.05f, 0.95f);
	g_hf2HeadYaw = GaxWrap180(g_hf2HeadYaw + GaxClampf(errYaw * headLerp, -cap, cap));
	g_hf2HeadPitch = GaxClampf(g_hf2HeadPitch + GaxClampf(errPit * headLerp, -cap, cap), -90.0f, 90.0f);

	bool locked = fabsf(GaxWrap180(wantYaw - g_hf2HeadYaw)) <= 6.0f;
	if (locked) tr.lockTicks++;
	else tr.lockTicks = 0;
	if (tr.lockTicks >= std::max((int)c.hf2Delay, 0)) {
		float bodyLerp = GaxClampf(0.18f * c.rotSpeed, 0.05f, 0.95f);
		float bcap = std::max(c.hf2Speed, 10.0f) * 0.75f;
		float bd = GaxWrap180(g_hf2HeadYaw - g_hf2BodyYaw);
		g_hf2BodyYaw = GaxWrap180(g_hf2BodyYaw + GaxClampf(bd * bodyLerp, -bcap, bcap));
	}

	*c.rotOut = {g_hf2HeadPitch, g_hf2HeadYaw};
	if (c.bodyYaw) *c.bodyYaw = g_hf2BodyYaw;
	if (c.headYaw) *c.headYaw = g_hf2HeadYaw;
}

// ---------------------------------------------------------------------------
// HeadFirstV3: dedicated prediction engine (velocity/acceleration/strafe/
// vertical/confidence) with its own head-first rotation controller. The
// engine steps once per aura tick per target and remembers history per actor.
// ---------------------------------------------------------------------------
struct GaxHf3State {
	long long serial = -1;     // last tick this target was seen
	bool hasPos = false;
	GaxV3 posPrev{0.0f, 0.0f, 0.0f};
	GaxV3 velEma{0.0f, 0.0f, 0.0f};
	GaxV3 velPrev{0.0f, 0.0f, 0.0f};
	GaxV3 accEma{0.0f, 0.0f, 0.0f};
	GaxV3 strafeDir{0.0f, 0.0f, 0.0f};
	bool hasStrafe = false;
	float curveEma = 0.0f;      // 0 straight .. 1 half turn per tick
	float predErr = 0.5f;       // blocks between last prediction and reality
	float confidence = 0.5f;    // 0..1
	int airTicks = 0;
	bool wasRising = false;
	bool landed = false;        // one-tick landing flag
	bool teleported = false;    // one-tick reset flag
	int stationaryTicks = 0;
	int lockedTicks = 0;        // consecutive ticks the head has been locked
};
static std::unordered_map<uintptr_t, GaxHf3State> g_gaxHf3;
static float g_hf3HeadYaw = 0.0f, g_hf3HeadPitch = 0.0f, g_hf3BodyYaw = 0.0f;
static Actor* g_hf3Target = nullptr;
static bool g_hf3Seeded = false;

static void GaxHf3EngineStep(GaxHf3State& st, const GaxV3& tPos, const GaxV3& tVel) {
	st.teleported = false;
	st.landed = false;
	bool consecutive = st.serial == g_gaxTickSerial - 1 && st.hasPos;

	// Sudden position change (teleport / respawn): nothing is reusable.
	if (consecutive) {
		float jx = tPos.x - st.posPrev.x, jy = tPos.y - st.posPrev.y, jz = tPos.z - st.posPrev.z;
		if (sqrtf(jx * jx + jy * jy + jz * jz) > 6.0f) {
			GaxHf3State fresh;
			fresh.velEma = tVel;  // smoothed velocity survives as a hint
			st = fresh;
			st.teleported = true;
			consecutive = false;
		}
	}

	GaxV3 accPrev = st.accEma;
	if (consecutive) {
		st.velEma.x = st.velEma.x * 0.55f + tVel.x * 0.45f;
		st.velEma.y = st.velEma.y * 0.55f + tVel.y * 0.45f;
		st.velEma.z = st.velEma.z * 0.55f + tVel.z * 0.45f;
	} else {
		st.velEma = tVel;
		st.accEma = {0.0f, 0.0f, 0.0f};
	}
	if (consecutive) {
		const float kAccMax = 0.8f;  // blocks/tick^2: above any legit move
		st.accEma.x = st.accEma.x * 0.4f + GaxClampf(st.velEma.x - st.velPrev.x, -kAccMax, kAccMax) * 0.6f;
		st.accEma.y = st.accEma.y * 0.4f + GaxClampf(st.velEma.y - st.velPrev.y, -kAccMax, kAccMax) * 0.6f;
		st.accEma.z = st.accEma.z * 0.4f + GaxClampf(st.velEma.z - st.velPrev.z, -kAccMax, kAccMax) * 0.6f;
	}
	// Strafe detection: heading change of the horizontal velocity.
	float hspeed = sqrtf(st.velEma.x * st.velEma.x + st.velEma.z * st.velEma.z);
	if (hspeed > 0.05f) {
		float dx = st.velEma.x / hspeed, dz = st.velEma.z / hspeed;
		if (st.hasStrafe) {
			float dot = GaxClampf(dx * st.strafeDir.x + dz * st.strafeDir.z, -1.0f, 1.0f);
			float turn = acosf(dot) / kGaxPi;  // 0 straight .. 1 half turn per tick
			st.curveEma = st.curveEma * 0.7f + GaxClampf(turn, 0.0f, 1.0f) * 0.3f;
		}
		st.strafeDir = {dx, 0.0f, dz};
		st.hasStrafe = true;
	} else {
		st.curveEma *= 0.7f;
	}
	// Vertical phase: rising, falling, landing (no invented physics).
	if (st.velEma.y > 0.12f) { st.airTicks++; st.wasRising = true; }
	else if (st.velEma.y < -0.12f) { st.airTicks++; st.wasRising = false; }
	else if (st.airTicks > 2) { st.landed = true; st.airTicks = 0; st.accEma.y *= 0.2f; }
	else { st.airTicks = 0; }
	float speed = sqrtf(st.velEma.x * st.velEma.x + st.velEma.y * st.velEma.y + st.velEma.z * st.velEma.z);
	if (speed < 0.02f) st.stationaryTicks++; else st.stationaryTicks = 0;
	// Confidence: how far last tick's prediction was from reality.
	if (consecutive) {
		float px = st.posPrev.x + st.velPrev.x + 0.5f * accPrev.x;
		float py = st.posPrev.y + st.velPrev.y + 0.5f * accPrev.y;
		float pz = st.posPrev.z + st.velPrev.z + 0.5f * accPrev.z;
		float ex = px - tPos.x, ey = py - tPos.y, ez = pz - tPos.z;
		st.predErr = st.predErr * 0.6f + sqrtf(ex * ex + ey * ey + ez * ez) * 0.4f;
	}
	float conf = GaxClampf(1.0f - st.predErr * 1.2f, 0.0f, 1.0f);
	conf *= 1.0f - 0.5f * GaxClampf(st.curveEma * 2.0f, 0.0f, 1.0f);  // curved movement lowers it
	if (st.stationaryTicks > 2) conf = 0.0f;
	st.confidence = st.confidence * 0.6f + conf * 0.4f;
	st.velPrev = st.velEma;
	st.posPrev = tPos;
	st.hasPos = true;
	st.serial = g_gaxTickSerial;
}

// Analytic future position at t ticks (velocity decays by r each tick).
static GaxV3 GaxHf3PredictAt(const GaxHf3State& st, const GaxV3& pos, float t) {
	float r = 0.7f;
	float vsum = r >= 0.999f ? t : (1.0f - powf(r, t)) / (1.0f - r);
	return {
		pos.x + st.velEma.x * vsum + 0.5f * st.accEma.x * t * t,
		pos.y + st.velEma.y * vsum + 0.5f * st.accEma.y * t * t,
		pos.z + st.velEma.z * vsum + 0.5f * st.accEma.z * t * t
	};
}

static void GaxHeadFirstV3(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 lpPos = GaxPos(lp);
	GaxV3 tPos = GaxPos(target);
	GaxV3 tVel = GaxVel(target);
	const GaxBox& box = GaxAABB(target);
	float height = GaxHeight(target);
	float width = box.upper.x - box.lower.x;

	uintptr_t key = (uintptr_t)target;
	GaxHf3State& st = g_gaxHf3[key];
	if (g_gaxHf3.size() > 48) g_gaxHf3.clear();
	GaxHf3EngineStep(st, tPos, tVel);

	// Horizon: base ticks scaled by confidence, hard-bounded.
	float horizon = 2.0f * (0.35f + 0.65f * st.confidence);
	horizon = GaxClampf(horizon, 0.0f, 5.0f);

	// Validated centre + engine displacement (applied exactly once).
	float cx = (box.lower.x + box.upper.x) * 0.5f;
	float cy = (box.lower.y + box.upper.y) * 0.5f;
	float cz = (box.lower.z + box.upper.z) * 0.5f;
	bool haveBox = std::isfinite(cx) && std::isfinite(cy) && std::isfinite(cz)
		&& std::isfinite(height) && height > 0.05f && std::isfinite(width) && width > 0.05f;
	float feetY = haveBox ? box.lower.y : tPos.y;
	float aimX = haveBox ? cx : tPos.x;
	float aimZ = haveBox ? cz : tPos.z;
	GaxV3 pred = GaxHf3PredictAt(st, tPos, horizon);
	if (haveBox) {
		const float maxD = 2.0f;
		aimX += GaxClampf((pred.x - tPos.x) * 1.0f, -maxD, maxD);
		aimZ += GaxClampf((pred.z - tPos.z) * 1.0f, -maxD, maxD);
	}
	// Vertical aim from the feet (never the centre twice).
	bool W = GaxKey(kGaxKeyW), A = GaxKey(kGaxKeyA), S = GaxKey(kGaxKeyS), D = GaxKey(kGaxKeyD);
	float heightOffset = 0.50f;
	if (W) heightOffset = 0.82f;   // dynamic: forward high
	if (S) heightOffset = 0.18f;   // dynamic: back low
	if (W && GaxKey(kGaxKeySpace)) heightOffset = 0.95f;
	float aimY = feetY + height * heightOffset;
	{
		float dy = (pred.y - tPos.y) * 1.0f;
		if (st.landed) dy = 0.0f;  // landing: no vertical lead
		aimY += GaxClampf(dy, -2.0f, 2.0f);
	}
	if (haveBox) {
		float dx = aimX - lpPos.x, dz = aimZ - lpPos.z;
		float dist = sqrtf(dx * dx + dz * dz);
		if (dist > 0.001f) {
			float sideX = -dz / dist;
			float sideZ =  dx / dist;
			float sideOffset = width * 0.75f;
			if (A && !D) {
				aimX += sideX * sideOffset;
				aimZ += sideZ * sideOffset;
			} else if (D && !A) {
				aimX -= sideX * sideOffset;
				aimZ -= sideZ * sideOffset;
			}
			if (W && A) {
				aimX += sideX * (sideOffset * 0.35f);
				aimZ += sideZ * (sideOffset * 0.35f);
			} else if (W && D) {
				aimX -= sideX * (sideOffset * 0.35f);
				aimZ -= sideZ * (sideOffset * 0.35f);
			}
		}
	}
	// Whole aim displacement stays inside the clamp of the centre.
	if (haveBox) {
		float ddx = aimX - cx, ddy = aimY - cy, ddz = aimZ - cz;
		float dd = sqrtf(ddx * ddx + ddy * ddy + ddz * ddz);
		if (dd > 2.0f && dd > 0.001f) {
			float s = 2.0f / dd;
			aimX = cx + ddx * s;
			aimY = cy + ddy * s;
			aimZ = cz + ddz * s;
		}
	}

	float wantPitch = c.rotOut->x, wantYaw = c.rotOut->y;
	if (!GaxAngleTo(aimX - lpPos.x, aimY - lpPos.y, aimZ - lpPos.z, wantPitch, wantYaw)) return;

	if (!g_hf3Seeded || g_hf3Target != target || !std::isfinite(g_hf3HeadYaw) || !std::isfinite(g_hf3BodyYaw)) {
		g_hf3HeadYaw = std::isfinite(c.rotOut->y) ? c.rotOut->y : wantYaw;
		g_hf3HeadPitch = std::isfinite(c.rotOut->x) ? c.rotOut->x : wantPitch;
		g_hf3BodyYaw = g_hf3HeadYaw;
		g_hf3Target = target;
		g_hf3Seeded = true;
	}
	float errYaw = GaxWrap180(wantYaw - g_hf3HeadYaw);
	float errPit = GaxClampf(wantPitch, -90.0f, 90.0f) - g_hf3HeadPitch;
	float err = std::max(fabsf(errYaw), fabsf(errPit));
	float headLerp = GaxClampf(c.hf3Smooth * c.rotSpeed, 0.05f, 0.95f);
	float cap = std::max(c.hf3Speed, 10.0f);
	headLerp *= GaxClampf(0.55f + 0.45f * st.confidence, 0.6f, 1.0f);  // low confidence: gentler
	if (st.curveEma > 0.25f) headLerp *= 1.15f;                      // curved movement: keep up
	if (err < 2.0f) headLerp *= 0.85f;                               // small error: fine tuning
	if (err > 70.0f) cap = std::max(cap, c.hf3Speed * 1.6f);         // large error: decisive
	headLerp = GaxClampf(headLerp, 0.05f, 0.95f);
	g_hf3HeadYaw = GaxWrap180(g_hf3HeadYaw + GaxClampf(errYaw * headLerp, -cap, cap));
	g_hf3HeadPitch = GaxClampf(g_hf3HeadPitch + GaxClampf(errPit * headLerp, -cap, cap), -90.0f, 90.0f);

	bool locked = fabsf(GaxWrap180(wantYaw - g_hf3HeadYaw)) <= 6.0f;
	if (locked) st.lockedTicks++; else st.lockedTicks = 0;
	if (st.lockedTicks >= std::max((int)c.hf3Delay, 0)) {
		float bodyLerp = GaxClampf(0.18f * c.rotSpeed, 0.05f, 0.95f);
		float bcap = std::max(c.hf3Speed, 10.0f) * 0.75f;
		float bd = GaxWrap180(g_hf3HeadYaw - g_hf3BodyYaw);
		g_hf3BodyYaw = GaxWrap180(g_hf3BodyYaw + GaxClampf(bd * bodyLerp, -bcap, bcap));
	}

	*c.rotOut = {g_hf3HeadPitch, g_hf3HeadYaw};
	if (c.bodyYaw) *c.bodyYaw = g_hf3BodyYaw;
	if (c.headYaw) *c.headYaw = g_hf3HeadYaw;
}

// ---------------------------------------------------------------------------
// HeadFirstV4: integrated predictive rotation. Same project conventions as
// V3 plus: pattern detection (stationary/straight/circle/alternating/jumpy/
// erratic), gravity-blended air prediction, a prediction-confidence gate,
// aim height fraction with hysteresis and a rotation controller with error
// growth/decay and oscillation damping. Head first, body follows delayed.
// (The defensive "incoming attack" half of this engine only feeds a movement
// module that does not exist here, so it is not ported.)
// ---------------------------------------------------------------------------
struct GaxHf4Track {
	long long serial = -1;     // last tick seen
	bool hasPos = false;
	GaxV3 posPrev{0.0f, 0.0f, 0.0f};
	GaxV3 velEma{0.0f, 0.0f, 0.0f};
	GaxV3 velPrev{0.0f, 0.0f, 0.0f};
	GaxV3 accEma{0.0f, 0.0f, 0.0f};
	float hspeed = 0.0f, vspeed = 0.0f;
	float curveEma = 0.0f;
	int strafeFlips = 0;
	GaxV3 strafeDir{0.0f, 0.0f, 0.0f};
	bool hasStrafeDir = false;
	int stationary = 0;
	int airTicks = 0;
	bool wasRising = false, jumped = false, landed = false, teleported = false;
	int sprintTicks = 0;
	float predErr = 0.3f;      // blocks between last t=1 prediction and reality
	float conf = 0.5f;         // 0..1
	GaxV3 pred1{0.0f, 0.0f, 0.0f};
	bool predValid = false;
	float aimFrac = 0.5f;      // aim height fraction (aim stability)
	int pattern = 0;           // 0 still, 1 straight, 3 circle, 4 alternating, 5 jumpy, 6 erratic
};
static std::unordered_map<uintptr_t, GaxHf4Track> g_gaxHf4;
static float g_hf4HeadYaw = 0.0f, g_hf4HeadPitch = 0.0f, g_hf4BodyYaw = 0.0f;
static Actor* g_hf4Target = nullptr;
static bool g_hf4Seeded = false;
// rotation-controller stability state (current target only)
static float g_hf4CtlErrPrev = 0.0f;
static int g_hf4CtlFlips = 0;
static long long g_hf4CtlFlipTick = -1000;
static int g_hf4CtlLocked = 0;

static void GaxHf4EngineStep(GaxHf4Track& st, Actor* opp, const GaxV3& pos) {
	st.landed = false;
	st.teleported = false;
	bool consecutive = st.serial == g_gaxTickSerial - 1 && st.hasPos;

	// Teleport-like jump: nothing is reusable.
	if (consecutive) {
		float jx = pos.x - st.posPrev.x, jy = pos.y - st.posPrev.y, jz = pos.z - st.posPrev.z;
		if (sqrtf(jx * jx + jy * jy + jz * jz) > 6.0f) {
			float frac = st.aimFrac;
			st = GaxHf4Track();
			st.aimFrac = frac;
			st.teleported = true;
			consecutive = false;
		}
	}

	GaxV3 vel = GaxVel(opp);
	if (consecutive) {
		st.velEma.x = st.velEma.x * 0.6f + vel.x * 0.4f;
		st.velEma.y = st.velEma.y * 0.6f + vel.y * 0.4f;
		st.velEma.z = st.velEma.z * 0.6f + vel.z * 0.4f;
	} else {
		st.velEma = vel;
		st.accEma = {0.0f, 0.0f, 0.0f};
	}
	st.velPrev = st.velEma;
	st.hspeed = sqrtf(st.velEma.x * st.velEma.x + st.velEma.z * st.velEma.z);
	st.vspeed = st.velEma.y;
	if (consecutive) {
		st.accEma.x = st.accEma.x * 0.5f + GaxClampf(st.velEma.x - st.velPrev.x, -0.5f, 0.5f) * 0.5f;
		st.accEma.y = st.accEma.y * 0.5f + GaxClampf(st.velEma.y - st.velPrev.y, -0.5f, 0.5f) * 0.5f;
		st.accEma.z = st.accEma.z * 0.5f + GaxClampf(st.velEma.z - st.velPrev.z, -0.5f, 0.5f) * 0.5f;
	}
	// Gravity blend while airborne (the game's own constant).
	if (st.airTicks > 2 && fabsf(st.accEma.y) < 0.05f)
		st.accEma.y = st.accEma.y * 0.5f + kGaxGravity * 0.5f;
	// Curve + reversals from the horizontal heading.
	float px = 0.0f, pz = 0.0f;
	if (st.hasStrafeDir) { px = st.strafeDir.x; pz = st.strafeDir.z; }
	if (st.hspeed > 0.05f) {
		float dx = st.velEma.x / st.hspeed, dz = st.velEma.z / st.hspeed;
		if (st.hasStrafeDir && consecutive) {
			float dot = GaxClampf(dx * px + dz * pz, -1.0f, 1.0f);
			float turn = acosf(dot) / kGaxPi;
			st.curveEma = st.curveEma * 0.7f + GaxClampf(turn, 0.0f, 1.0f) * 0.3f;
			if (dot < -0.5f) st.strafeFlips = std::min(st.strafeFlips + 2, 10);  // reversal
			else if (dot > 0.7f && st.strafeFlips > 0) st.strafeFlips--;
		}
		st.strafeDir = {dx, 0.0f, dz};
		st.hasStrafeDir = true;
	} else {
		st.curveEma *= 0.7f;
	}
	// Sprint: sustained fast horizontal movement.
	if (st.hspeed > 0.24f) st.sprintTicks = std::min(st.sprintTicks + 1, 30); else st.sprintTicks = 0;
	// Vertical phase.
	if (st.vspeed > 0.12f) { st.airTicks++; st.wasRising = true; st.jumped = true; }
	else if (st.vspeed < -0.12f) { st.airTicks++; st.wasRising = false; st.jumped = false; }
	else {
		if (st.airTicks > 2) st.landed = true;
		st.airTicks = 0;
		st.jumped = false;
	}
	if (st.hspeed < 0.02f) st.stationary++; else st.stationary = 0;
	// Behavior pattern.
	int pattern = 1;  // straight
	if (st.stationary > 6) pattern = 0;
	else if (st.strafeFlips >= 4 && st.curveEma < 0.30f) pattern = 4;       // alternating strafe
	else if (st.curveEma > 0.30f) pattern = 3;                              // circle
	else if (st.jumped || st.airTicks > 0) pattern = 5;                     // jumpy
	else if (st.strafeFlips >= 2) pattern = 6;                              // erratic
	st.pattern = pattern;
	// Prediction error: last tick's t=1 prediction vs the observed position.
	if (consecutive && st.predValid) {
		float ex = st.pred1.x - pos.x, ey = st.pred1.y - pos.y, ez = st.pred1.z - pos.z;
		st.predErr = st.predErr * 0.6f + GaxClampf(sqrtf(ex * ex + ey * ey + ez * ez), 0.0f, 2.0f) * 0.4f;
	}
	// Confidence: error, velocity consistency, turning, reversals, continuity.
	float consistency = 1.0f;
	if (st.hspeed > 0.05f) {
		float rx = vel.x - st.velEma.x, rz = vel.z - st.velEma.z;
		consistency = GaxClampf(1.0f - sqrtf(rx * rx + rz * rz) * 4.0f, 0.0f, 1.0f);
	}
	float conf = 0.35f * GaxClampf(1.0f - st.predErr * 1.2f, 0.0f, 1.0f)
	           + 0.25f * consistency
	           + 0.20f * GaxClampf(1.0f - st.curveEma * 2.0f, 0.0f, 1.0f)
	           + 0.10f * GaxClampf(1.0f - st.strafeFlips * 0.1f, 0.0f, 1.0f)
	           + 0.10f * (consecutive ? 1.0f : 0.0f);
	if (st.stationary > 2) conf = 0.0f;
	if (st.teleported) conf = 0.0f;
	conf = GaxClampf(conf, 0.0f, 1.0f);
	st.conf = st.conf * 0.6f + conf * 0.4f;
	st.posPrev = pos;
	st.hasPos = true;
	st.serial = g_gaxTickSerial;
}

// Adaptive horizon for this opponent (bounded ticks).
static float GaxHf4Horizon(const GaxHf4Track& st) {
	float h = 3.0f;
	switch (st.pattern) {
		case 0: h *= 0.4f; break;   // stationary: minimal prediction
		case 1: break;              // straight: velocity
		case 3: h *= 0.7f; break;   // circle
		case 4: h *= 0.6f; break;   // alternating
		case 5: h *= 0.8f; break;   // jumpy
		case 6: h *= 0.5f; break;   // erratic
		default: break;
	}
	h *= 0.4f + 0.6f * st.conf;                            // confidence scales the horizon
	if (st.sprintTicks > 3) h *= 1.15f;                    // sprint keeps direction
	if ((st.accEma.x * st.velEma.x + st.accEma.z * st.velEma.z) < -0.01f) h *= 0.75f;  // braking
	h = std::max(h, 1.0f);
	return GaxClampf(h, 1.0f, 8.0f);
}

// Analytic future position (velocity kept per tick + acceleration + gravity blend).
static GaxV3 GaxHf4PredictAt(const GaxHf4Track& st, const GaxV3& pos, float t) {
	float vsum = (1.0f - powf(kGaxKeepVel, t)) / (1.0f - kGaxKeepVel);
	return {
		pos.x + st.velEma.x * vsum + 0.5f * st.accEma.x * t * t,
		pos.y + st.velEma.y * vsum + 0.5f * st.accEma.y * t * t,
		pos.z + st.velEma.z * vsum + 0.5f * st.accEma.z * t * t
	};
}

// Predicted AABB: real dimensions moved to the predicted position, validated.
static GaxBox GaxHf4PredBox(const GaxBox& cur, const GaxV3& feet, const GaxV3& predFeet) {
	GaxBox b;
	b.lower = {predFeet.x + (cur.lower.x - feet.x), predFeet.y + (cur.lower.y - feet.y), predFeet.z + (cur.lower.z - feet.z)};
	b.upper = {predFeet.x + (cur.upper.x - feet.x), predFeet.y + (cur.upper.y - feet.y), predFeet.z + (cur.upper.z - feet.z)};
	bool ok = std::isfinite(b.lower.x) && std::isfinite(b.lower.y) && std::isfinite(b.lower.z) &&
	          std::isfinite(b.upper.x) && std::isfinite(b.upper.y) && std::isfinite(b.upper.z) &&
	          b.upper.x > b.lower.x && b.upper.y > b.lower.y && b.upper.z > b.lower.z;
	if (!ok) b = cur;  // never produce invalid geometry: fall back to the real box
	return b;
}

// Aim height fraction: dynamic by the player's own keys, torso pull on fast
// targets, jump/fall aware, hysteresis so the point does not hop.
static float GaxHf4AimFraction(GaxHf4Track& st, bool kW, bool kS, bool kSp) {
	float frac = 0.5f;
	if (kW) frac = 0.82f;  // dynamic (forward high)
	if (kS) frac = 0.18f;  // dynamic (back low)
	if (kW && kSp) frac = 0.95f;
	if (st.hspeed > 0.10f) frac = frac * 0.75f + 0.5f * 0.25f;  // fast targets pull toward torso
	if (st.jumped) frac = std::min(frac + 0.20f, 0.95f);
	if (st.vspeed < -0.12f) frac = std::max(frac - 0.15f, 0.15f);
	if (st.landed) frac = 0.5f;
	st.aimFrac = st.aimFrac * 0.6f + frac * 0.4f;  // hysteresis
	return st.aimFrac;
}

static void GaxHeadFirstV4(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxV3 lpPos = GaxPos(lp);
	GaxV3 tPos = GaxPos(target);
	const GaxBox& box = GaxAABB(target);
	float height = GaxHeight(target);

	uintptr_t key = (uintptr_t)target;
	if (g_gaxHf4.size() > 48) g_gaxHf4.clear();
	GaxHf4Track& st = g_gaxHf4[key];
	GaxHf4EngineStep(st, target, tPos);
	// remember this tick's t=1 prediction for next tick's error check
	st.pred1 = GaxHf4PredictAt(st, tPos, 1.0f);
	st.predValid = true;

	// AdaptivePredictionManager: predicted position with a confidence gate.
	float horizon = GaxHf4Horizon(st);
	int tAim = (int)GaxClampf(horizon, 1.0f, 4.0f);
	GaxV3 predFeet = tPos;
	float confGate = GaxClampf(st.conf / 0.25f, 0.0f, 1.0f);
	if (st.predValid && confGate > 0.0f) {
		GaxV3 p = GaxHf4PredictAt(st, tPos, (float)tAim);
		float lead = 1.0f * confGate;
		if (st.pattern == 4) lead *= 0.6f;  // alternating strafe: shorter lead
		if (st.pattern == 3) lead *= 0.75f;  // circle: shorter lead
		if (st.strafeFlips >= 2) lead *= 0.6f;  // direction change: shorter lead
		predFeet = {tPos.x + (p.x - tPos.x) * lead, tPos.y + (p.y - tPos.y) * lead, tPos.z + (p.z - tPos.z) * lead};
	}

	// PredictedAABB + AimPointEngine.
	GaxBox predBox = GaxHf4PredBox(box, tPos, predFeet);
	bool kW = GaxKey(kGaxKeyW), kS = GaxKey(kGaxKeyS), kSp = GaxKey(kGaxKeySpace);
	float frac = GaxHf4AimFraction(st, kW, kS, kSp);
	float aimX = (predBox.lower.x + predBox.upper.x) * 0.5f;
	float aimZ = (predBox.lower.z + predBox.upper.z) * 0.5f;
	float aimY = predBox.lower.y + height * frac;
	aimY = GaxClampf(aimY, predBox.lower.y + 0.1f, predBox.upper.y - 0.1f);

	// Attack validation: never lead the aim past our own range.
	{
		float dx = aimX - lpPos.x, dz = aimZ - lpPos.z;
		float dist = sqrtf(dx * dx + dz * dz);
		float maxDist = GaxClampf(c.aimLimit, 1.0f, 150.0f) * 0.95f;
		if (dist > maxDist && dist > 0.001f) {
			float k = maxDist / dist;
			aimX = lpPos.x + dx * k;
			aimZ = lpPos.z + dz * k;
		}
	}

	float wantPitch = c.rotOut->x, wantYaw = c.rotOut->y;
	if (!GaxAngleTo(aimX - lpPos.x, aimY - lpPos.y, aimZ - lpPos.z, wantPitch, wantYaw)) return;

	// RotationController (own state, independent of V1-V3). Switching targets
	// reseeds it; no snap when it engages.
	if (!g_hf4Seeded || g_hf4Target != target || !std::isfinite(g_hf4HeadYaw) || !std::isfinite(g_hf4BodyYaw)) {
		g_hf4HeadYaw = std::isfinite(c.rotOut->y) ? c.rotOut->y : wantYaw;
		g_hf4HeadPitch = std::isfinite(c.rotOut->x) ? c.rotOut->x : wantPitch;
		g_hf4BodyYaw = g_hf4HeadYaw;
		g_hf4Target = target;
		g_hf4Seeded = true;
		g_hf4CtlErrPrev = 0.0f;
		g_hf4CtlFlips = 0;
		g_hf4CtlFlipTick = -1000;
		g_hf4CtlLocked = 0;
	}
	float errYaw = GaxWrap180(wantYaw - g_hf4HeadYaw);
	float errPit = GaxClampf(wantPitch, -90.0f, 90.0f) - g_hf4HeadPitch;
	float err = std::max(fabsf(errYaw), fabsf(errPit));
	float lerp = GaxClampf(c.hf4Smooth * c.rotSpeed, 0.05f, 0.95f);
	lerp *= GaxClampf(0.55f + 0.45f * st.conf, 0.6f, 1.0f);      // low confidence: gentler
	if (st.hspeed > 0.15f) lerp *= 1.10f;                        // fast target: keep up
	if (st.curveEma > 0.25f) lerp *= 1.12f;                      // turning: keep up
	if (err < 2.0f) lerp *= 0.85f;                               // fine tuning near the target
	lerp = GaxClampf(lerp, 0.05f, 0.95f);
	// Step cap grows with the error and shrinks when approaching, so
	// overshoot decays.
	float stepCap = GaxClampf(32.0f, 5.0f, 90.0f);
	stepCap *= GaxClampf(err / 30.0f, 0.35f, 1.0f);
	if (err < 10.0f) stepCap *= 0.3f + 0.07f * err;
	// Oscillation damping: halving when the error sign keeps flipping.
	if ((errYaw > 0.0f) != (g_hf4CtlErrPrev > 0.0f) && fabsf(g_hf4CtlErrPrev) > 0.5f) {
		if (g_gaxTickSerial - g_hf4CtlFlipTick <= 6) g_hf4CtlFlips++;
		else g_hf4CtlFlips = 1;
		g_hf4CtlFlipTick = g_gaxTickSerial;
	}
	if (g_hf4CtlFlips >= 2) { lerp *= 0.5f; g_hf4CtlFlips = 0; }
	g_hf4CtlErrPrev = errYaw;
	g_hf4HeadYaw = GaxWrap180(g_hf4HeadYaw + GaxClampf(errYaw * lerp, -stepCap, stepCap));
	g_hf4HeadPitch = GaxClampf(g_hf4HeadPitch + GaxClampf(errPit * lerp, -stepCap, stepCap), -90.0f, 90.0f);
	bool locked = fabsf(GaxWrap180(wantYaw - g_hf4HeadYaw)) <= 5.0f;
	if (locked) g_hf4CtlLocked++; else g_hf4CtlLocked = 0;
	if (g_hf4CtlLocked >= std::max((int)c.hf4Delay, 0)) {
		float bodyLerp = GaxClampf(0.18f * c.rotSpeed, 0.05f, 0.95f);
		float bcap = std::max(c.hf4Speed, 10.0f) * 0.75f;
		float bd = GaxWrap180(g_hf4HeadYaw - g_hf4BodyYaw);
		g_hf4BodyYaw = GaxWrap180(g_hf4BodyYaw + GaxClampf(bd * bodyLerp, -bcap, bcap));
	}

	*c.rotOut = {g_hf4HeadPitch, g_hf4HeadYaw};
	if (c.bodyYaw) *c.bodyYaw = g_hf4BodyYaw;
	if (c.headYaw) *c.headYaw = g_hf4HeadYaw;
}

// ---------------------------------------------------------------------------
// HvHGod: classifies the enemy's style every tick (10-sample window, three
// sightings + 8-tick hold = stable style) and picks the matching rotation.
// ---------------------------------------------------------------------------
enum GaxStyle { GAX_STYLE_SPINNER, GAX_STYLE_JITTER, GAX_STYLE_SNAP, GAX_STYLE_AIR,
	GAX_STYLE_STRAFER, GAX_STYLE_LOCKED, GAX_STYLE_IDLE, GAX_STYLE_UNKNOWN };
struct GaxHvhSample { float yaw, x, y, z; };
struct GaxHvhTrack {
	std::vector<GaxHvhSample> samples;
	long long lastTick = -1;
	GaxStyle style = GAX_STYLE_UNKNOWN, pending = GAX_STYLE_UNKNOWN;
	int pendingCount = 0;
	long long heldSince = LLONG_MIN;
};
static std::map<uintptr_t, GaxHvhTrack> g_gaxHvh;

static GaxStyle GaxHvhClassify(const GaxHvhTrack& t, float meX, float meZ) {
	const std::vector<GaxHvhSample>& s = t.samples;
	if (s.size() < 4) return GAX_STYLE_UNKNOWN;
	float sumAbs = 0, maxAbs = 0, net = 0;
	int signChanges = 0, prevSign = 0;
	for (size_t i = 1; i < s.size(); i++) {
		float d = GaxWrap180(s[i].yaw - s[i - 1].yaw), a = fabsf(d);
		sumAbs += a; net += d;
		if (a > maxAbs) maxAbs = a;
		if (a > 2.0f) {
			int sg = d > 0 ? 1 : -1;
			if (prevSign != 0 && sg != prevSign) signChanges++;
			prevSign = sg;
		}
	}
	int n = (int)s.size() - 1;
	float meanAbs = sumAbs / n;

	float aimErrSum = 0;
	for (const GaxHvhSample& smp : s) {
		float bearing = (float)(-atan2((double)(meX - smp.x), (double)(meZ - smp.z)) * 57.29577951308232);
		aimErrSum += fabsf(GaxWrap180(smp.yaw - bearing));
	}
	float meanAimErr = aimErrSum / s.size();

	const GaxHvhSample& first = s.front(); const GaxHvhSample& last = s.back();
	float vx = (last.x - first.x) / n, vz = (last.z - first.z) / n, vy = (last.y - first.y) / n;
	float toMeX = meX - last.x, toMeZ = meZ - last.z;
	float dist = fmaxf(sqrtf(toMeX * toMeX + toMeZ * toMeZ), 0.001f);
	float lateral = fabsf(vx * (-toMeZ / dist) + vz * (toMeX / dist));

	if (meanAbs >= 25.0f && signChanges <= 1 && fabsf(net) >= meanAbs * n * 0.7f) return GAX_STYLE_SPINNER;
	if (meanAbs >= 8.0f && signChanges >= 4) return GAX_STYLE_JITTER;
	if (maxAbs >= 40.0f && meanAbs < 12.0f) return GAX_STYLE_SNAP;
	if (vy > 0.15f || vy < -0.35f) return GAX_STYLE_AIR;
	if (lateral >= 0.12f && meanAimErr < 45.0f) return GAX_STYLE_STRAFER;
	if (meanAimErr < 20.0f && meanAbs < 8.0f) return GAX_STYLE_LOCKED;
	return GAX_STYLE_IDLE;
}

// One sample per full aura tick; style is sticky with 3-sightings + 8-tick hold.
static GaxStyle GaxHvhUpdate(Actor* target, LocalPlayer* lp) {
	uintptr_t id = (uintptr_t)target;
	GaxV3 p = GaxPos(target), e = GaxPos(lp);
	if (g_gaxHvh.size() > 32 && g_gaxHvh.find(id) == g_gaxHvh.end()) g_gaxHvh.clear();
	GaxHvhTrack& t = g_gaxHvh[id];
	long long tick = g_gaxTickSerial;
	if (tick != t.lastTick) {
		t.lastTick = tick;
		t.samples.push_back({GaxYaw(target), p.x, p.y, p.z});
		if (t.samples.size() > 10) t.samples.erase(t.samples.begin());
	}
	GaxStyle detected = GaxHvhClassify(t, e.x, e.z);
	if (detected == t.style) {
		t.pending = detected; t.pendingCount = 0;
	} else {
		if (detected == t.pending) t.pendingCount++; else { t.pending = detected; t.pendingCount = 1; }
		bool heldLongEnough = t.heldSince == LLONG_MIN || tick - t.heldSince >= 8;
		if (t.pendingCount >= 3 && heldLongEnough) {
			t.style = detected; t.heldSince = tick; t.pendingCount = 0;
		}
	}
	return t.style;
}

// Profile: enemy style -> the rotation to use.
static int GaxHvhStep(Actor* target, LocalPlayer* lp) {
	switch (GaxHvhUpdate(target, lp)) {
		case GAX_STYLE_SPINNER: return GAX_ROT_ATOMIC;
		case GAX_STYLE_JITTER: return GAX_ROT_SMOOTH;
		case GAX_STYLE_SNAP: return GAX_ROT_NEMESIS;
		case GAX_STYLE_AIR: return GAX_ROT_AIRHVH;
		case GAX_STYLE_STRAFER: return GAX_ROT_FRONTSTRAFE;
		case GAX_STYLE_LOCKED: return GAX_ROT_ASTRAL;
		case GAX_STYLE_IDLE: return GAX_ROT_SMOOTH;
		default: return GAX_ROT_FRONTSX;
	}
}


// Angular distance (degrees) between the look direction (yaw, pitch in degrees)
// and the point of the target's hitbox closest to the attacker's eye. Used by
// the swing gate: a swing thrown outside kGaxHitAngleDeg is thrown at
// something other than the target.
static float GaxViewAngleTo(LocalPlayer* lp, Actor* a, float viewYaw, float viewPitch) {
	const GaxBox& b = GaxAABB(a);
	GaxV3 e = GaxPos(lp);
	float cx = GaxClampf(e.x, b.lower.x, b.upper.x);
	float cy = GaxClampf(e.y, b.lower.y, b.upper.y);
	float cz = GaxClampf(e.z, b.lower.z, b.upper.z);
	float dx = cx - e.x, dy = cy - e.y, dz = cz - e.z;
	float dist = sqrtf(dx * dx + dy * dy + dz * dz);
	if (dist < 0.001f) return 0.0f;
	float tyaw = -atan2f(dx, dz) * kGaxRad2Deg;
	float tpitch = asinf(GaxClampf(dy / dist, -1.0f, 1.0f)) * -kGaxRad2Deg;
	float dyaw = GaxWrap180(tyaw - viewYaw);
	float dpitch = tpitch - viewPitch;
	return sqrtf(dyaw * dyaw + dpitch * dpitch);
}

// Squared distance from a point to the closest face of a box (0 when inside),
// for target acquisition and reach checks measured to the hitbox instead of
// to the feet.
static float GaxClosestDistSq(const GaxV3& p, const GaxBox& b) {
	float dx = 0.0f, dy = 0.0f, dz = 0.0f;
	if (p.x < b.lower.x) dx = b.lower.x - p.x; else if (p.x > b.upper.x) dx = p.x - b.upper.x;
	if (p.y < b.lower.y) dy = b.lower.y - p.y; else if (p.y > b.upper.y) dy = p.y - b.upper.y;
	if (p.z < b.lower.z) dz = b.lower.z - p.z; else if (p.z > b.upper.z) dz = p.z - b.upper.z;
	return dx * dx + dy * dy + dz * dz;
}

// ---------------------------------------------------------------------------
// FLORA: polar profiles weight the Smooth step (never overshoot: |w| <= 1).
// The look and base rate come from GaxSmooth unchanged; the profile only
// rescales the step it already decided. Flora Auto picks the profile from the
// HvH classifier's current style.
// ---------------------------------------------------------------------------
static FloraMath::Kind GaxFloraAutoKind(GaxStyle st) {
	switch (st) {
		case GAX_STYLE_JITTER: case GAX_STYLE_SNAP: return FloraMath::Kind::Mimosa;   // dynamic answer
		case GAX_STYLE_SPINNER: return FloraMath::Kind::Orchid;                       // irregular pattern
		case GAX_STYLE_IDLE: case GAX_STYLE_LOCKED: return FloraMath::Kind::Lotus;    // stable
		default: return FloraMath::Kind::Sunflower;   // STRAFER, AIR, UNKNOWN: progressive default
	}
}
static FloraMath::Params GaxFloraCurrent(const GaxRotCtx& c) {
	FloraMath::Params p;
	p.sunK = (int)std::lrintf(c.floraSunK); p.sunC = c.floraSunC; p.sunRho = c.floraSunRho;
	p.mimM = (int)std::lrintf(c.floraMimM); p.mimS = c.floraMimS;
	p.lotK = (int)std::lrintf(c.floraLotK); p.lotS = c.floraLotS;
	p.orcN = (int)std::lrintf(c.floraOrcN); p.orcM = (int)std::lrintf(c.floraOrcM); p.orcLam = c.floraOrcLam;
	return FloraMath::Sanitize(p);
}
static void GaxFlora(GaxRotCtx& c, Actor* target, LocalPlayer* lp, FloraMath::Kind kind) {
	GaxRot before = *c.rotOut;
	GaxSmooth(c, target, lp);
	GaxRot after = *c.rotOut;
	float dY = GaxWrap180(after.y - before.y);
	float dP = after.x - before.x;
	if (!std::isfinite(dY)) dY = 0.0f;
	if (!std::isfinite(dP)) dP = 0.0f;
	float mag = sqrtf(dY * dY + dP * dP);          // magnitude of the step (proxy of the angular error)
	float w = FloraMath::Weight(kind, mag, GaxFloraCurrent(c));
	c.rotOut->y = GaxWrap180(before.y + dY * w);
	c.rotOut->x = GaxWrap90(before.x + dP * w);
}
static void GaxFloraAuto(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	GaxFlora(c, target, lp, GaxFloraAutoKind(GaxHvhUpdate(target, lp)));
}

// Aim-spot layer names, shared with the UI combo in gatyo_aura.h.
static const char* kGaxAimSpotNames[] = {"Reach (eye level)", "Vanilla (leave mode's pitch)", "Head", "Feet"};
static const int kGaxAimSpotCount = 4;

// Horizontal ray distance from the eye to the near face of a box (XZ slab
// test). -1 when the ray misses the box or the eye is inside it.
static float GaxBoxSlabDist(const GaxV3& eye, float ux, float uz, const GaxBox& box) {
	float tEnter = 0.0f, tExit = 1e9f;
	if (fabsf(ux) < 1e-6f) {
		if (eye.x < box.lower.x || eye.x > box.upper.x) return -1.0f;
	} else {
		float ta = (box.lower.x - eye.x) / ux, tb = (box.upper.x - eye.x) / ux;
		if (ta > tb) { float t = ta; ta = tb; tb = t; }
		if (ta > tEnter) tEnter = ta;
		if (tb < tExit) tExit = tb;
	}
	if (fabsf(uz) < 1e-6f) {
		if (eye.z < box.lower.z || eye.z > box.upper.z) return -1.0f;
	} else {
		float ta = (box.lower.z - eye.z) / uz, tb = (box.upper.z - eye.z) / uz;
		if (ta > tb) { float t = ta; ta = tb; tb = t; }
		if (ta > tEnter) tEnter = ta;
		if (tb < tExit) tExit = tb;
	}
	if (tExit < tEnter) return -1.0f;
	return tEnter > 0.001f ? tEnter : -1.0f;
}

// Layer the chosen body part on top of the rotation the active mode produced,
// keeping the mode's yaw (its horizontal sweep / corner cycle) untouched: only
// the pitch is re-aimed so the ray comes out at the chosen height of the near
// face of the hitbox. Reach — the point of the hitbox nearest to our own eye
// level — is the spot that maximises legitimate reach, because Minecraft
// measures reach as the distance from the attacker's eye to the nearest point
// of the target's hitbox. Vanilla skips the layer entirely.
static void GaxAimSpotLayer(GaxRotCtx& c, Actor* target, LocalPlayer* lp) {
	if (c.aimSpot == 1) return;
	GaxV3 eye = GaxPos(lp);
	const GaxBox& box = GaxAABB(target);
	float wantY;
	switch (c.aimSpot) {
		case 2: wantY = box.upper.y - 0.2f; break;                       // Head
		case 3: wantY = box.lower.y + 0.1f; break;                       // Feet
		default: wantY = GaxClampf(eye.y, box.lower.y, box.upper.y); break;  // Reach
	}
	// Minecraft yaw: 0 faces +Z and yaw = -atan2f(dx, dz), so the horizontal
	// aim direction is (-sin(yaw), cos(yaw)).
	float yaw = c.rotOut->y / kGaxRad2Deg;
	float ux = -sinf(yaw), uz = cosf(yaw);
	float t = GaxBoxSlabDist(eye, ux, uz, box);
	if (t <= 0.001f) return;  // miss or eye inside the box: keep the mode's pitch
	float dy = wantY - eye.y;
	float dist = sqrtf(t * t + dy * dy);
	if (dist <= 0.001f) return;
	float pitch = GaxWrap90(asinf(GaxClampf(dy / dist, -1.0f, 1.0f)) * -kGaxRad2Deg);
	if (!std::isfinite(pitch)) return;
	c.rotOut->x = pitch;
}

} // namespace eclient_gatyo_aura
