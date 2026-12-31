#!/usr/bin/env bash
# Compile the pinned unadapted native source in isolation. This is the E-Client
# archive the adapter is built from, NOT an injectable Astral library: its JNI
# bootstrap and UI need the adapter and the Android.mk module rename from
# prepare-astral-adapter.py first. The artifact keeps the upstream name.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ZIP="$ROOT/EClient_ImGui_1.21.111.zip"
EXPECTED=b5256cfc21fa243d0cf36df89a068d01ae8e576ab58767bc218642d768c7f6ea
NDK="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-}}"
if [[ -z "$NDK" || ! -x "$NDK/ndk-build" ]]; then
    echo 'Set ANDROID_NDK_HOME (or ANDROID_NDK_ROOT) to an installed Android NDK.' >&2
    exit 1
fi
if [[ ! -f "$ZIP" ]] || [[ "$(sha256sum "$ZIP" | cut -d' ' -f1)" != "$EXPECTED" ]]; then
    echo 'Astral source archive is missing or does not match the expected SHA-256.' >&2
    exit 1
fi
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
# Only extract the native source, never the archive's stale generated build output.
unzip -q "$ZIP" 'EClient_ImGui/app/src/main/jni/*' -d "$WORK"
JNI="$WORK/EClient_ImGui/app/src/main/jni"
test -f "$JNI/Android.mk"
# Insert this before BUILD_SHARED_LIBRARY so ndk-build sees it for the module.
sed -i '/^include $(BUILD_SHARED_LIBRARY)/i LOCAL_LDFLAGS += -Wl,-z,max-page-size=16384' "$JNI/Android.mk"
"$NDK/ndk-build" \
    NDK_PROJECT_PATH="$WORK" \
    APP_BUILD_SCRIPT="$JNI/Android.mk" \
    NDK_APPLICATION_MK="$JNI/Application.mk" \
    APP_ABI=arm64-v8a \
    NDK_LIBS_OUT="$WORK/libs" NDK_OUT="$WORK/obj" \
    -j"$(getconf _NPROCESSORS_ONLN)"
# The pinned archive is unadapted E-Client source: its Android.mk keeps
# `LOCAL_MODULE := eclient_host`, so ndk-build emits libeclient_host.so here.
LIB="$WORK/libs/arm64-v8a/libeclient_host.so"
test -s "$LIB"
OUT="$ROOT/build/astral-native-staging"
mkdir -p "$OUT"
cp "$LIB" "$OUT/libeclient_host.so"
echo "Native compile output: $OUT/libeclient_host.so"
echo 'Staging only: do not inject this unadapted library into Minecraft.'
