#include "host/MinecraftHost.h"
#include <jni.h>
#include <android/log.h>

namespace {
constexpr const char* TAG = "AstralJNI";
}

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    (void)vm;
    __android_log_print(ANDROID_LOG_INFO, TAG, "Astral native library loaded by host process");
    astral_runtime::host::MinecraftHost::instance().start();
    return JNI_VERSION_1_6;
}

extern "C" JNIEXPORT void JNICALL
Java_com_astral_core_runtime_NativeRuntimeBridge_nativeHostStop(JNIEnv*, jclass) {
    astral_runtime::host::MinecraftHost::instance().stop();
}
