#include "bridge/GameBridge.h"
#include "bridge/LoopbackBridge.h"

#include <jni.h>

namespace astral_runtime {
namespace {
LoopbackBridge loopback;
}
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_astral_core_runtime_NativeRuntimeBridge_nativeStart(JNIEnv*, jclass) {
    const bool ok = astral_runtime::GameBridge::instance().initialize();
    astral_runtime::loopback.start(nullptr);
    return ok ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_astral_core_runtime_NativeRuntimeBridge_nativeStop(JNIEnv*, jclass) {
    astral_runtime::loopback.stop();
    astral_runtime::GameBridge::instance().shutdown();
}
