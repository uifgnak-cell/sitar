#!/bin/bash
# macOS のアプリ、VST3、Audio Unit (Apple シリコン / Intel 両対応)。Xcode コマンドラインツールが必要
set -euo pipefail; cd "$(dirname "$0")/.."; THIRD=${THIRD:-$PWD/third}; S=$THIRD/vst3sdk; B=out/mac; mkdir -p $B/sdk dist/mac
A="-arch arm64 -arch x86_64 -mmacosx-version-min=11.0"; F="$A -O3 -ffast-math -std=c++17 -w -fvisibility=hidden -DNDEBUG -DRELEASE=1 -I$S -I$THIRD/miniaudio"
for f in font_body font_head; do clang $A -O1 -c assets/$f.c -o $B/$f.o; done
clang++ $F -x objective-c++ -fobjc-arc -c platform/main.cpp -o $B/main.o & P1=$!; clang++ $F -x objective-c++ -fobjc-arc -c vst3/plugin.cpp -o $B/plugin.o & P2=$!; wait $P1; wait $P2
SDK=$(sed -n 's/^SDK="\(.*\)"$/\1/p' build.sh); for f in $SDK public.sdk/source/main/macmain.cpp; do echo $f; done | xargs -P 4 -I{} sh -c "clang++ $F -c $S/{} -o $B/sdk/\$(echo {} | tr / _).o"
FW="-framework Cocoa -framework QuartzCore -framework CoreFoundation"
APP=dist/mac/Sitar.app/Contents; mkdir -p $APP/MacOS $APP/Resources; cp apple/Info-mac.plist $APP/Info.plist; cp apple/Sitar.icns $APP/Resources/
clang++ $A -o $APP/MacOS/Sitar $B/main.o $B/font_*.o $FW -framework CoreMIDI -framework CoreAudio -framework AudioToolbox -framework AudioUnit
V=dist/mac/Sitar.vst3/Contents; mkdir -p $V/MacOS $V/Resources; cp apple/Info-vst3.plist $V/Info.plist; printf 'BNDL????' > $V/PkgInfo
clang++ $A -bundle -exported_symbols_list $S/public.sdk/source/main/macexport.exp -o $V/MacOS/Sitar $B/plugin.o $B/font_*.o $B/sdk/*.o $FW
# Audio Unit (Logic Pro / GarageBand 用)。VST3 を中に入れ、Steinberg の公式ラッパーで AU として見せる
W=$S/public.sdk/source/vst/auwrapper; K=$THIRD/AudioUnitSDK; mkdir -p $B/au
AF="$A -O2 -w -DNDEBUG -DRELEASE=1 -DSMTG_AUWRAPPER_USES_AUSDK -DCA_USE_AUDIO_PLUGIN_ONLY=0 -DSMTG_AUCocoaUIBase_CLASS_NAME=SMTG_AUCocoaUIBase_SitarOngen -I$S -I$K/include"
for f in auwrapper aucocoaview NSDataIBStream; do clang++ $AF -std=c++20 -c $W/$f.mm -o $B/au/$f.o; done
for f in $K/src/AudioUnitSDK/*.cpp; do echo $f; done | xargs -P 4 -I{} sh -c "clang++ $AF -std=c++20 -c {} -o $B/au/k_\$(basename {}).o"
for f in $(ls $S/public.sdk/source/vst/hosting/*.cpp | grep -v module) $S/public.sdk/source/vst/utility/*.cpp $S/public.sdk/source/vst/vsteditcontroller.cpp $S/public.sdk/source/vst/vstpresetfile.cpp $S/public.sdk/source/common/{commonstringconvert,memorystream}.cpp $S/base/source/fdynlib.cpp; do echo $f; done | xargs -P 4 -I{} sh -c "clang++ $AF -std=c++17 -c {} -o $B/au/h_\$(basename {}).o"
libtool -static -o $B/au/libsupport.a $B/au/h_*.o $(ls $B/sdk/*.o | grep -v -E 'macmain|moduleinit|pluginfactory|singlecomponent') 2>/dev/null
C=dist/mac/Sitar.component/Contents; mkdir -p $C/MacOS $C/Resources; cp apple/Info-au.plist $C/Info.plist; printf 'BNDL????' > $C/PkgInfo; rm -rf "${C:?}/Resources/plugin.vst3"; cp -R dist/mac/Sitar.vst3 "$C/Resources/plugin.vst3"; cp licenses/audiounitsdk.txt "$C/Resources/"
clang++ $A -bundle -dead_strip -o $C/MacOS/Sitar $B/au/auwrapper.o $B/au/aucocoaview.o $B/au/NSDataIBStream.o $B/au/k_*.o $B/au/libsupport.a -framework AudioUnit -framework AudioToolbox -framework CoreMIDI -framework CoreAudio -framework CoreFoundation -framework Carbon -framework Cocoa
# 開発者証明書がないときは仮署名。SIGN に証明書名を入れると正式な署名になる
for b in dist/mac/Sitar.app dist/mac/Sitar.vst3 dist/mac/Sitar.component/Contents/Resources/plugin.vst3 dist/mac/Sitar.component; do codesign --force --options runtime -s "${SIGN:--}" $b; codesign --verify --strict $b; done
lipo -info $APP/MacOS/Sitar $V/MacOS/Sitar $C/MacOS/Sitar
