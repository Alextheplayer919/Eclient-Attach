#pragma once
// Astral pop sound: plays the sound the user picked in the Pop Sound module
// whenever the server broadcasts a totem activation near the player.
//
// The trigger lives in astral_pop::PopCounterOnNetPop (the same deduped
// signal the Pop Counter uses; a pop that arrives through both channels
// plays once). This header caches the Java class in JNI_OnLoad so playback
// is a plain GetEnv + CallStaticVoidMethod from any attached thread.
// poof = astral-adapter/sounds/poof.ogg, lolz = astral-adapter/sounds/lolz.wav;
// both ship inside the APK assets under astral_sounds/ (see
// tools/inject-astral-sounds.py) and play through android.media.SoundPool.
#include <jni.h>

namespace astral_popsound {

static JavaVM* g_vm = nullptr;
static jclass g_cls = nullptr;
static jmethodID g_play = nullptr;

static void OnJNIOnLoad(JavaVM* vm, JNIEnv* env) {
	g_vm = vm;
	if (!env) return;
	jclass cls = env->FindClass("com/astral/host/AstralSound");
	if (!cls) { env->ExceptionClear(); return; }
	g_cls = (jclass)env->NewGlobalRef(cls);
	env->DeleteLocalRef(cls);
	g_play = env->GetStaticMethodID(g_cls, "play", "(I)V");
	if (!g_play) { env->ExceptionClear(); return; }
}

// popSound and popSoundVariant are injected into variables.h by
// tools/prepare-astral-adapter.py (astral_adapter_popsound block).
static bool Enabled() { return popSound; }

static void playVariantNow() {
#if defined(__ANDROID__)
	if (!g_vm || !g_play) return;
	JNIEnv* env = nullptr;
	if (g_vm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK || !env) return;
	env->CallStaticVoidMethod(g_cls, g_play, (jint)(popSoundVariant == 1 ? 1 : 0));
	if (env->ExceptionCheck()) env->ExceptionClear();
#endif
}

// In-game trigger: only while the module is on.
static void PlayPop() {
	if (!popSound) return;
	playVariantNow();
}

// Settings-page preview: always plays so the button never sits silent.
static void PreviewPop() { playVariantNow(); }

}  // namespace astral_popsound
