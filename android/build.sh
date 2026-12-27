#!/bin/bash
# NDK なしで APK を作る。必要: clang lld aapt dalvik-exchange zipalign apksigner libandroid-23-java, JDK
set -e; cd "$(dirname "$0")"; B=../out/android; rm -rf $B; mkdir -p $B/cls $B/apk ../dist; J=$(dirname $(find /usr/lib/jvm -name jni.h | head -1)); AJ=/usr/lib/android-sdk/platforms/android-23/android.jar
for a in arm64-v8a:aarch64-linux-android23:-mno-outline-atomics x86_64:x86_64-linux-android23:-msse4.2; do IFS=: read abi t fl <<<"$a"; d=$B/$abi; mkdir -p $d $B/apk/lib/$abi
  C="clang --target=$t -O3 -ffast-math -fPIC -ffreestanding -fbuiltin -nostdlibinc -fvisibility=hidden -ffunction-sections -fdata-sections -fno-stack-protector $fl"
  clang --target=$t -fPIC -ffreestanding -fno-builtin -w -x c - -c -o $d/libm.o <<<"$(for s in sinf cosf expf powf log10f tanhf atan2f sin cos pow fmod acos exp; do echo "void $s(void){}"; done)"
  clang --target=$t -fPIC -ffreestanding -fno-builtin -w -x c - -c -o $d/libc.o <<<"$(for s in memcpy memset memmove memcmp strlen strcmp strncmp strchr strrchr malloc realloc free atof snprintf clock_gettime; do echo "void $s(void){}"; done)"
  ld.lld -shared -soname libm.so -o $d/libm.so $d/libm.o; ld.lld -shared -soname libc.so -o $d/libc.so $d/libc.o
  $C -std=c++17 -w -fno-exceptions -fno-rtti -fno-threadsafe-statics -Iinc -isystem $J -isystem $J/linux -c jni.cpp -o $d/jni.o
  for f in font_body font_head; do $C -c ../assets/$f.c -o $d/$f.o; done
  ld.lld -shared -soname libsitar.so --gc-sections -z max-page-size=16384 -z relro -z now --hash-style=both --no-undefined -s -o $B/apk/lib/$abi/libsitar.so $d/jni.o $d/font_body.o $d/font_head.o -L$d -lm -lc; done
javac -nowarn --release 8 -encoding UTF-8 -cp $AJ -d $B/cls src/jp/sitar/ongen/*.java 2>&1 | grep -v -E "^warning|^Note|^[0-9]+ warn|Picked up" || true
dalvik-exchange --dex --min-sdk-version=23 --output=$B/apk/classes.dex $B/cls 2>&1 | grep -v "Picked up" || true
aapt package -f -M AndroidManifest.xml -S res -I $AJ -F $B/u.apk
(cd $B/apk && aapt add ../u.apk classes.dex lib/*/libsitar.so >/dev/null); zipalign -f -p 16384 $B/u.apk $B/a.apk 2>/dev/null || zipalign -f -p 4 $B/u.apk $B/a.apk
K=../sitar-debug.keystore; [ -f $K ] || keytool -genkeypair -keystore $K -storepass android -keypass android -alias sitar -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Sitar Ongen" 2>/dev/null
apksigner sign --ks $K --ks-pass pass:android --min-sdk-version 23 --out ../dist/SitarOngen.apk $B/a.apk; rm -f ../dist/*.idsig
