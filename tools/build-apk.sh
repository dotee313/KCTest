#!/bin/sh
# =============================================================================
#  build-apk.sh - بناء KCTest كملف APK قابل للتثبيت (ARM64 + ARM32)
#  لا يحتاج Gradle ولا طرفية على الهاتف.
# =============================================================================
set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
SDK=${ANDROID_SDK_ROOT:-/data/data/com.foxdebug.acode/cache/opencode/android-sdk}
NDK=$(ls -d "$SDK"/ndk/* 2>/dev/null | head -1)
BT=${ANDROID_BUILD_TOOLS:-$SDK/build-tools/34.0.0}
SYS="$NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot"
RES="$NDK/toolchains/llvm/prebuilt/linux-x86_64/lib/clang/18"
LINKLIB=${ANDROID_LINKLIB:-/data/data/com.foxdebug.acode/cache/opencode/android-linklib}
JAR="$SDK/platforms/android-34/android.jar"
API=21
TARGET_API=33
OUT="$ROOT/build/apk"
DIST="$ROOT/dist"
APK="$DIST/KCTest-v0.2.0.apk"

AAPT2=${AAPT2:-/tmp/aapt2x/data/data/com.termux/files/usr/bin/aapt2}
AAPT2_LIBS=${AAPT2_LIBS:-/tmp/termux-root/data/data/com.termux/files/usr/lib}

mkdir -p "$OUT/jni/arm64-v8a" "$OUT/jni/armeabi-v7a" "$OUT/classes" "$OUT/dex" "$OUT/gen" "$DIST"
rm -rf "$OUT/res" "$OUT/res_apk" "$OUT/res.flata"
rm -f "$OUT/AndroidManifest.xml" "$OUT/resources.arsc" "$OUT/resources.ap_"

INC="-I$ROOT/src -I$ROOT/src/core -I$ROOT/src/game -I$ROOT/src/world -I$ROOT/src/render -I$ROOT/src/ui -I$ROOT/src/kctest"

echo "+ بناء JNI (ARM64, Android $API)..."
clang++ -std=c++17 -O2 -fPIC -shared --target=aarch64-linux-android$API \
    --sysroot="$SYS" -resource-dir="$RES" $INC \
    -I"$SYS/usr/include/c++/v1" -I"$SYS/usr/include/aarch64-linux-android" \
    -nostdinc++ -fuse-ld=lld -L"$SYS/usr/lib/aarch64-linux-android/$API" \
    -L"$LINKLIB" \
    "$ROOT/apps/kctest_jni.cpp" -o "$OUT/jni/arm64-v8a/libkctest.so" \
    -lc++ -lm -ldl -llog
cp "$SYS/usr/lib/aarch64-linux-android/libc++_shared.so" "$OUT/jni/arm64-v8a/"

echo "+ بناء JNI (ARM32, Android $API)..."
clang++ -std=c++17 -O2 -fPIC -shared --target=armv7a-linux-androideabi$API \
    --sysroot="$SYS" -resource-dir="$RES" $INC \
    -I"$SYS/usr/include/c++/v1" -I"$SYS/usr/include/arm-linux-androideabi" \
    -nostdinc++ -fuse-ld=lld -L"$SYS/usr/lib/arm-linux-androideabi/$API" \
    -L"$LINKLIB" \
    "$ROOT/apps/kctest_jni.cpp" -o "$OUT/jni/armeabi-v7a/libkctest.so" \
    -lc++ -lm -ldl -llog
cp "$SYS/usr/lib/arm-linux-androideabi/libc++_shared.so" "$OUT/jni/armeabi-v7a/"

echo "+ ترجمة Java..."
CLASSES=$(find "$ROOT/android/app/src/main/java" -name '*.java')
javac -encoding UTF-8 -source 17 -target 17 -classpath "$JAR" \
    -d "$OUT/classes" $CLASSES

echo "+ تحويل إلى dex..."
java -cp "$BT/lib/d8.jar" com.android.tools.r8.D8 \
    --lib "$JAR" --min-api $API --output "$OUT/dex" \
    $(find "$OUT/classes" -name '*.class')

echo "+ إنشاء AndroidManifest.xml وresources.arsc..."
mkdir -p "$OUT/res/drawable"
cp "$ROOT/assets/icon.png" "$OUT/res/drawable/app_icon.png"
LD_LIBRARY_PATH=$AAPT2_LIBS "$AAPT2" compile --dir "$OUT/res" -o "$OUT/res.flata"
LD_LIBRARY_PATH=$AAPT2_LIBS "$AAPT2" link -o "$OUT/resources.ap_" -I "$JAR" \
    --manifest "$ROOT/android/app/src/main/AndroidManifest.xml" \
    --java "$OUT/gen" -R "$OUT/res.flata" \
    --min-sdk-version $API --target-sdk-version $TARGET_API
python3 - "$OUT/resources.ap_" "$OUT" "$OUT/res_apk" <<'PY'
import sys, zipfile, os
z = zipfile.ZipFile(sys.argv[1])
for n in z.namelist():
    if n in ('AndroidManifest.xml', 'resources.arsc'):
        out = os.path.join(sys.argv[2], n)
    elif n.startswith('res/'):
        out = os.path.join(sys.argv[3], n)
    else:
        continue
    os.makedirs(os.path.dirname(out), exist_ok=True)
    open(out, 'wb').write(z.read(n))
PY

echo "+ تجميع APK..."
EXTRA=""
if [ -f "$OUT/resources.arsc" ]; then
    EXTRA="resources.arsc=$OUT/resources.arsc"
fi
for f in $(find "$OUT/res_apk/res" -type f 2>/dev/null); do
    EXTRA="$EXTRA ${f#$OUT/res_apk/}=$f"
done
for f in "$ROOT"/assets/sprites/*.png; do
    [ -f "$f" ] && EXTRA="$EXTRA assets/sprites/$(basename "$f")=$f"
done
python3 "$ROOT/tools/package_apk.py" "$OUT/unsigned.apk" \
    "$OUT/AndroidManifest.xml" "$OUT/dex/classes.dex" "$OUT/jni" $EXTRA

echo "+ توقيع APK..."
KS=${ANDROID_DEBUG_KEYSTORE:-/public/.android/debug.keystore}
"$BT/apksigner" sign --ks "$KS" --ks-key-alias androiddebugkey \
    --ks-pass pass:android --key-pass pass:android \
    --v1-signing-enabled true --v2-signing-enabled true --v3-signing-enabled true \
    --out "$APK" "$OUT/unsigned.apk"

echo "+ تحقّق..."
"$BT/apksigner" verify --verbose "$APK" | head -10
sha256sum "$APK"
ls -lh "$APK"
echo "✓ جاهز: $APK"
