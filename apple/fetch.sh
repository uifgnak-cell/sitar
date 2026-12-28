#!/bin/bash
# 外部ライブラリーを取得する
set -euo pipefail; cd "$(dirname "$0")/.."; mkdir -p third; cd third
[ -d miniaudio ] || git clone --depth 1 https://github.com/mackron/miniaudio
[ -d vst3sdk ] || { git clone --depth 1 https://github.com/steinbergmedia/vst3sdk; (cd vst3sdk; git submodule update --init --depth 1 base public.sdk pluginterfaces cmake); }
[ -d AudioUnitSDK ] || git clone --depth 1 https://github.com/apple/AudioUnitSDK
[ -d AudioUnitSDK-1.1.0 ] || git clone -q --depth 1 -b AudioUnitSDK-1.1.0 https://github.com/apple/AudioUnitSDK AudioUnitSDK-1.1.0   # 新しい版で作れないときの予備
