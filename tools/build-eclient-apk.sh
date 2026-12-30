#!/usr/bin/env bash
set -euo pipefail
# CI log archives are not reachable from everywhere; mirror the tail of the
# log as GitHub annotations so failures are visible from the checks API.
last_step=startup
trap 'code=$?; if [ $code -ne 0 ]; then echo "::error::build-eclient-apk.sh failed at line $LINENO (last step: $last_step), exit $code"; fi' ERR
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
APK="${1:?Usage: build-eclient-apk.sh input.apk [output.apk]}"
OUTPUT="${2:-$ROOT/out/eclient-experimental-arm64.apk}"
NDK="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-}}"
: "${ANDROID_SDK_ROOT:?Set ANDROID_SDK_ROOT}"
[[ -x "$NDK/ndk-build" ]] || { echo 'Android NDK not found' >&2; exit 1; }
command -v d8 >/dev/null
python3 "$ROOT/tools/check-eclient-target.py" "$APK"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
ZIP="$ROOT/EClient_ImGui_1.21.111.zip"
echo 'b5256cfc21fa243d0cf36df89a068d01ae8e576ab58767bc218642d768c7f6ea  '"$ZIP" | sha256sum -c -
unzip -q "$ZIP" 'EClient_ImGui/app/src/main/jni/*' -d "$WORK"
JNI="$WORK/EClient_ImGui/app/src/main/jni"
python3 "$ROOT/tools/prepare-eclient-adapter.py" "$JNI"
last_step=ndk-build
set +e
"$NDK/ndk-build" NDK_PROJECT_PATH="$WORK" APP_BUILD_SCRIPT="$JNI/Android.mk" \
 NDK_APPLICATION_MK="$JNI/Application.mk" APP_ABI=arm64-v8a \
 NDK_LIBS_OUT="$WORK/libs" NDK_OUT="$WORK/obj" -j"$(getconf _NPROCESSORS_ONLN)" >"$WORK/build.log" 2>&1
ndkb_code=$?
set -e
if [ $ndkb_code -ne 0 ]; then
  tail -c 300000 "$WORK/build.log" >&2
  grep -E 'error|FAILED' "$WORK/build.log" | head -10 | while IFS= read -r line; do
    line=${line//'%'/'%25'}; line=${line//$'\n'/'%0A'}; line=${line//$'\r'/'%0D'}
    echo "::error::$line"
  done
  exit "$ndkb_code"
fi
# Verify Java/native entrypoints on the actual linked library, before packaging.
mapfile -t NM_TOOLS < <(find "$NDK/toolchains/llvm/prebuilt" -path '*/bin/llvm-nm' -type f -print)
[[ ${#NM_TOOLS[@]} == 1 ]] || { echo "Expected one NDK llvm-nm" >&2; exit 1; }
python3 "$ROOT/tools/check-eclient-jni.py" "${NM_TOOLS[0]}" "$WORK/libs/arm64-v8a/libeclient_host.so"
last_step=javac
mkdir -p "$WORK/classes" "$WORK/dex" "$(dirname "$OUTPUT")"
mapfile -d '' JAVA_FILES < <(find "$ROOT/eclient-adapter/java" -name '*.java' -print0)
javac -source 8 -target 8 -classpath "$ANDROID_SDK_ROOT/platforms/android-35/android.jar" \
 -d "$WORK/classes" "${JAVA_FILES[@]}"
(cd "$WORK/classes" && jar cf "$WORK/adapter.jar" .)
d8 --min-api 26 --output "$WORK/dex" "$WORK/adapter.jar"
last_step=apk-patch
ECLIENT_LOADER_SOURCE="$ROOT/eclient-adapter/loader.smali" ECLIENT_EXTRA_DEX="$WORK/dex/classes.dex" \
 bash "$ROOT/tools/patch-minecraft-apk.sh" "$APK" "$WORK/libs/arm64-v8a/libeclient_host.so" "$OUTPUT"
