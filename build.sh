#!/bin/bash
# 使い方: ./build.sh linux|windows|android|all
#   THIRD: vst3sdk と miniaudio を置いたフォルダー
set -e; cd "$(dirname "$0")"; THIRD=${THIRD:-$PWD/../third}; S=$THIRD/vst3sdk; O=out; mkdir -p $O/obj dist
F="-O3 -ffast-math -std=c++17 -w -Wno-psabi -fvisibility=hidden -DNDEBUG -DRELEASE=1 -I$S -I$THIRD/miniaudio"
SDK="base/source/baseiids.cpp base/source/fbuffer.cpp base/source/fdebug.cpp base/source/fobject.cpp base/source/fstreamer.cpp base/source/fstring.cpp base/source/timer.cpp base/source/updatehandler.cpp base/thread/source/fcondition.cpp base/thread/source/flock.cpp pluginterfaces/base/conststringtable.cpp pluginterfaces/base/coreiids.cpp pluginterfaces/base/funknown.cpp pluginterfaces/base/ustring.cpp public.sdk/source/common/commoniids.cpp public.sdk/source/common/pluginview.cpp public.sdk/source/main/pluginfactory.cpp public.sdk/source/main/moduleinit.cpp public.sdk/source/vst/vstbus.cpp public.sdk/source/vst/vstinitiids.cpp public.sdk/source/vst/vstparameters.cpp public.sdk/source/vst/vstsinglecomponenteffect.cpp public.sdk/source/vst/vstcomponentbase.cpp"
build() { # 名前 CXX CC 追加フラグ main.cpp用ライブラリー プラグイン用ライブラリー
  local n=$1 X=$2 C=$3 A=$4 d=$O/obj/$1; mkdir -p $d; ls $S/$5 >/dev/null
  for f in font_body font_head; do $C -c assets/$f.c -o $d/$f.o; done
  $X $F $A -c platform/main.cpp -o $d/main.o & $X $F $A -c vst3/plugin.cpp -o $d/plugin.o & wait
  for f in $SDK $5; do echo $f; done | xargs -P 2 -I{} sh -c "$X $F $A -c $S/{} -o $d/\$(echo {} | tr / _).o"; }
if [ "$1" = linux ] || [ "$1" = all ]; then
  build linux g++ gcc "-fPIC -msse2" public.sdk/source/main/linuxmain.cpp; d=$O/obj/linux; gcc -std=c99 -O2 -fPIC -fno-builtin -c platform/compat.c -o $d/compat.o
  g++ -s -o "dist/sitar-ongen" $d/main.o $d/font_*.o $d/compat.o -static-libstdc++ -static-libgcc -lX11 -lasound -lpthread -ldl -lm
  P="dist/Sitar.vst3/Contents/x86_64-linux"; mkdir -p "$P"; g++ -s -shared -o "$P/Sitar.so" $d/plugin.o $d/font_*.o $d/*.cpp.o $d/compat.o -static-libstdc++ -static-libgcc -Wl,--no-undefined -Wl,--exclude-libs,ALL -lX11 -lpthread -ldl -lm; fi
if [ "$1" = windows ] || [ "$1" = all ]; then
  build win x86_64-w64-mingw32-g++-posix x86_64-w64-mingw32-gcc-posix "-msse2 -D_WIN32_WINNT=0x0A00 -DUNICODE -D_UNICODE" public.sdk/source/main/dllmain.cpp; d=$O/obj/win
  x86_64-w64-mingw32-windres platform/app.rc -o $d/rc.o
  x86_64-w64-mingw32-g++-posix -s -static -mwindows -o "dist/SitarOngen.exe" $d/main.o $d/font_*.o $d/rc.o -lwinmm -lws2_32 -lcomdlg32 -lshell32 -lgdi32 -lole32 -luuid -liphlpapi
  P="dist/Sitar.vst3/Contents/x86_64-win"; mkdir -p "$P"; x86_64-w64-mingw32-g++-posix -s -static -shared -o "$P/Sitar.vst3" $d/plugin.o $d/font_*.o $d/*.cpp.o -lwinmm -lws2_32 -lcomdlg32 -lshell32 -lgdi32 -lole32 -luuid; fi
if [ "$1" = android ] || [ "$1" = all ]; then android/build.sh; fi
