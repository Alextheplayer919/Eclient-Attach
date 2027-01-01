#pragma once
// Astral custom combat sounds: plays the sound the user picked in the Pop
// Sound module whenever the server broadcasts a totem activation, and the
// hit sound whenever an attacked target is reported hurt (see
// custom_sounds.h).
//
// The totem trigger lives in astral_pop::PopCounterOnNetPop (the same deduped
// signal the Pop Counter uses; a pop that arrives through both channels
// plays once). This header caches the Java class in JNI_OnLoad so playback
// is a plain GetEnv + CallStaticVoidMethod from any attached thread.
//
// Sound pool (all ship inside the APK assets under astral_sounds/, see
// tools/inject-astral-sounds.py): variant 0 = poof.ogg, 1 = lolz.wav,
// 2 = totem_pop.ogg, 3 = use_totem.ogg. The popSound* variables are injected
// into variables.h by tools/prepare-astral-adapter.py (astral_adapter_popsound
// block): popSound (master on/off, the module row toggle), popSoundTotem
// (0 = None, 1..4 = sounds above) and popSoundHit (same scale).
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

static bool Enabled() { return popSound; }

// Java-side pool index for a stored 1-based selection (0 = None).
static void PlayVariant(int index) {  // 0..3, see pool list above
#if defined(__ANDROID__)
	if (index < 0 || index > 3) return;
	if (!g_vm || !g_play) return;
	JNIEnv* env = nullptr;
	if (g_vm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK || !env) return;
	env->CallStaticVoidMethod(g_cls, g_play, (jint)index);
	if (env->ExceptionCheck()) env->ExceptionClear();
#else
	(void)index;
#endif
}

// In-game trigger: only while the module is on and a totem sound is picked.
static void PlayPop() {
	if (!popSound || popSoundTotem <= 0) return;
	PlayVariant(popSoundTotem - 1);
}

// In-game hit trigger: only while the module is on and a hit sound is picked.
static void PlayHit() {
	if (!popSound || popSoundHit <= 0) return;
	PlayVariant(popSoundHit - 1);
}

// Settings-page previews: always play so the buttons never sit silent.
static void PreviewPop() { PlayVariant(popSoundTotem > 0 ? popSoundTotem - 1 : 0); }
static void PreviewHit() { PlayVariant(popSoundHit > 0 ? popSoundHit - 1 : 0); }

}  // namespace astral_popsound
