#!/bin/bash
# macOS のアプリ、VST3、Audio Unit (Apple シリコン / Intel 両対応)。Xcode コマンドラインツールが必要
# 一部が失敗しても残りを作り、最後にまとめて知らせる
set -uo pipefail; cd "$(dirname "$0")/.."; THIRD=${THIRD:-$PWD/third}; S=$THIRD/vst3sdk; B=out/mac; mkdir -p $B/sdk $B/au dist/mac; BAD=""
A="-arch arm64 -arch x86_64 -mmacosx-version-min=11.0"; F="$A -O3 -ffast-math -std=c++17 -w -fvisibility=hidden -DNDEBUG -DRELEASE=1 -I$S -I$THIRD/miniaudio"
# cc_all 出力先の頭 フラグ ファイル... : 4 つずつ並行してコンパイル
cc_all() { local out=$1 fl=$2 r=0 f p pids=""; shift 2; for f in "$@"; do clang++ $fl -c "$f" -o "$out$(basename "$(dirname "$f")")_$(basename "$f").o" & pids="$pids $!"; if [ $(echo $pids | wc -w) -ge 4 ]; then for p in $pids; do wait $p || r=1; done; pids=""; fi; done; for p in $pids; do wait $p || r=1; done; return $r; }
FW="-framework Cocoa -framework QuartzCore -framework CoreFoundation -framework CoreMIDI"
for f in font_body font_head; do clang $A -O1 -c assets/$f.c -o $B/$f.o || exit 1; done
SDK=""; for f in $(sed -n 's/^SDK="\(.*\)"$/\1/p' build.sh); do SDK="$SDK $S/$f"; done

app() { local C=dist/mac/Sitar.app/Contents; mkdir -p $C/MacOS $C/Resources; cp apple/Info-mac.plist $C/Info.plist; cp apple/Sitar.icns $C/Resources/
  clang++ $F -x objective-c++ -fobjc-arc -c platform/main.cpp -o $B/main.o && clang++ $A -o $C/MacOS/Sitar $B/main.o $B/font_*.o $FW -framework CoreMIDI -framework CoreAudio -framework AudioToolbox -framework AudioUnit; }
vst() { local C=dist/mac/Sitar.vst3/Contents; mkdir -p $C/MacOS $C/Resources; cp apple/Info-vst3.plist $C/Info.plist; printf 'BNDL????' > $C/PkgInfo
  clang++ $F -x objective-c++ -fobjc-arc -c vst3/plugin.cpp -o $B/plugin.o && cc_all $B/sdk/ "$F" $SDK $S/public.sdk/source/main/macmain.cpp && clang++ $A -bundle -exported_symbols_list $S/public.sdk/source/main/macexport.exp -o $C/MacOS/Sitar $B/plugin.o $B/font_*.o $B/sdk/*.o $FW; }
# Audio Unit (Logic Pro / GarageBand 用)。VST3 を中に入れ、Steinberg の公式ラッパーで AU として見せる
au() { local K=$1 STD=$2 W=$S/public.sdk/source/vst/auwrapper O=$B/au/$2 C=dist/mac/Sitar.component/Contents; mkdir -p $O $C/MacOS $C/Resources; echo "Audio Unit: $K $STD"
  local AF="$A -O2 -w -DNDEBUG -DRELEASE=1 -DSMTG_AUWRAPPER_USES_AUSDK -DCA_USE_AUDIO_PLUGIN_ONLY=0 -DSMTG_AUCocoaUIBase_CLASS_NAME=SMTG_AUCocoaUIBase_SitarOngen -I$S -I$K/include"
  cc_all $O/w_ "$AF -std=$STD" $W/auwrapper.mm $W/aucocoaview.mm $W/NSDataIBStream.mm && cc_all $O/k_ "$AF -std=$STD" $K/src/AudioUnitSDK/*.cpp && cc_all $O/h_ "$AF -std=c++17" $(ls $S/public.sdk/source/vst/hosting/*.cpp | grep -v module) $S/public.sdk/source/vst/utility/*.cpp $S/public.sdk/source/vst/vsteditcontroller.cpp $S/public.sdk/source/vst/vstpresetfile.cpp $S/public.sdk/source/common/commonstringconvert.cpp $S/public.sdk/source/common/memorystream.cpp $S/base/source/fdynlib.cpp || return 1
  libtool -static -o $O/libsupport.a $O/h_*.o $(ls $B/sdk/*.o | grep -v -E 'macmain|moduleinit|pluginfactory|singlecomponent') 2>/dev/null || return 1
  cp apple/Info-au.plist $C/Info.plist; printf 'BNDL????' > $C/PkgInfo; rm -rf "${C:?}/Resources/plugin.vst3"; cp -R dist/mac/Sitar.vst3 "$C/Resources/plugin.vst3"; cp licenses/audiounitsdk.txt "$C/Resources/"
  clang++ $A -bundle -dead_strip -o $C/MacOS/Sitar $O/w_*.o $O/k_*.o $O/libsupport.a -framework AudioUnit -framework AudioToolbox -framework CoreMIDI -framework CoreAudio -framework CoreFoundation -framework Carbon -framework Cocoa; }

app || BAD="$BAD アプリ"; vst || BAD="$BAD VST3"
au $THIRD/AudioUnitSDK c++2b || au $THIRD/AudioUnitSDK-1.1.0 c++17 || BAD="$BAD AudioUnit"
# 開発者証明書がないときは仮署名。SIGN に証明書名を入れると正式な署名になる
for b in dist/mac/Sitar.app dist/mac/Sitar.vst3 dist/mac/Sitar.component/Contents/Resources/plugin.vst3 dist/mac/Sitar.component; do [ -f $b/Contents/MacOS/Sitar ] || continue; codesign --force --options runtime -s "${SIGN:--}" $b && codesign --verify --strict $b || BAD="$BAD 署名:$b"; lipo -info $b/Contents/MacOS/Sitar; done
[ -z "$BAD" ] || { echo "失敗:$BAD"; exit 1; }
