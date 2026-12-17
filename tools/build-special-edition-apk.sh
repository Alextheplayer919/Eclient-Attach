#!/usr/bin/env bash
# Special edition: the standard Apollon E-Client build with the Melody PC-port
# overlay applied (apollon-adapter/melody/*). Produces a SEPARATE APK; the
# regular build (tools/build-apollon-apk.sh) is untouched and never runs the
# overlay. Same prerequisites as the standard build: ANDROID_SDK_ROOT,
# ANDROID_NDK_HOME (28.2.13676358) and build-tools 35.0.0 on PATH.
#
# Each stage sets $STEP and emits a ::error:: annotation on failure so the
# failing stage is visible in the check-run annotations (job logs are large).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
APK="${1:?Usage: build-special-edition-apk.sh input.apk [output.apk]}"
OUTPUT="${2:-$ROOT/out/eclient-melody-special-arm64.apk}"
NDK="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-}}"
: "${ANDROID_SDK_ROOT:?Set ANDROID_SDK_ROOT}"
STEP='prereqs'
trap 'echo "::error::[special-edition] FAILED in step [$STEP] at script line $LINENO (exit code $?)"' ERR
[[ -x "$NDK/ndk-build" ]] || { echo 'Android NDK not found' >&2; exit 1; }
command -v d8 >/dev/null

STEP='1/9 check-apollon-target'
python3 "$ROOT/tools/check-apollon-target.py" "$APK"

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
ZIP="$ROOT/Apollon_Client_ImGui_v4.62_1.21.111 (3).zip"

STEP='2/9 archive sha256'
echo '593318306a96ae907d3cf35734b751966c45fdb93c515420394bd0f374cce40a  '"$ZIP" | sha256sum -c -

STEP='3/9 extract jni'
unzip -q "$ZIP" 'Apollon_Client_ImGui/app/src/main/jni/*' -d "$WORK"
JNI="$WORK/Apollon_Client_ImGui/app/src/main/jni"

STEP='4/9 prepare-apollon-adapter'
python3 "$ROOT/tools/prepare-apollon-adapter.py" "$JNI"

STEP='5/9 prepare-special-edition overlay'
python3 "$ROOT/tools/prepare-special-edition.py" "$JNI"

STEP='6/9 ndk-build'
NLOG="$WORK/ndk-build.log"
if ! "$NDK/ndk-build" NDK_PROJECT_PATH="$WORK" APP_BUILD_SCRIPT="$JNI/Android.mk" \
 NDK_APPLICATION_MK="$JNI/Application.mk" APP_ABI=arm64-v8a \
 NDK_LIBS_OUT="$WORK/libs" NDK_OUT="$WORK/obj" -j"$(getconf _NPROCESSORS_ONLN)" >"$NLOG" 2>&1; then
  echo '::error::[special-edition] ndk-build failed; compiler error lines follow:'
  grep -E "error:" "$NLOG" | head -12 | while IFS= read -r line; do echo "::error::${line:0:450}"; done
  tail -3 "$NLOG" | while IFS= read -r line; do echo "::error::ndk-tail: ${line:0:450}"; done
  exit 2
fi
tail -3 "$NLOG"

STEP='7/9 JNI symbol check'
mapfile -t NM_TOOLS < <(find "$NDK/toolchains/llvm/prebuilt" -path '*/bin/llvm-nm' -type f -print)
[[ ${#NM_TOOLS[@]} == 1 ]] || { echo "Expected one NDK llvm-nm" >&2; exit 1; }
python3 "$ROOT/tools/check-apollon-jni.py" "${NM_TOOLS[0]}" "$WORK/libs/arm64-v8a/libeclient_host.so"

STEP='8/9 adapter dex'
mkdir -p "$WORK/classes" "$WORK/dex" "$(dirname "$OUTPUT")"
mapfile -d '' JAVA_FILES < <(find "$ROOT/apollon-adapter/java" -name '*.java' -print0)
javac -source 8 -target 8 -classpath "$ANDROID_SDK_ROOT/platforms/android-35/android.jar" \
 -d "$WORK/classes" "${JAVA_FILES[@]}"
(cd "$WORK/classes" && jar cf "$WORK/adapter.jar" .)
d8 --min-api 26 --output "$WORK/dex" "$WORK/adapter.jar"

STEP='9/9 patch and sign APK'
ECLIENT_LOADER_SOURCE="$ROOT/apollon-adapter/loader.smali" ECLIENT_EXTRA_DEX="$WORK/dex/classes.dex" \
 bash "$ROOT/tools/patch-minecraft-apk.sh" "$APK" "$WORK/libs/arm64-v8a/libeclient_host.so" "$OUTPUT"
