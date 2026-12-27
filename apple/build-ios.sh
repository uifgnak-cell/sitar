#!/bin/bash
# iPhone / iPad アプリ。署名なしの .ipa を作る (実機に入れるには署名が要る)
set -euo pipefail; cd "$(dirname "$0")/ios"; command -v xcodegen >/dev/null || brew install xcodegen; xcodegen generate; R=$PWD/../..; mkdir -p $R/dist/ios
xcodebuild -quiet -project Sitar.xcodeproj -scheme Sitar -configuration Release -sdk iphoneos -destination 'generic/platform=iOS' -derivedDataPath $R/out/ios CODE_SIGNING_ALLOWED=NO build
T=$(mktemp -d); mkdir $T/Payload; cp -R $R/out/ios/Build/Products/Release-iphoneos/Sitar.app $T/Payload/; (cd $T && zip -qry Sitar-unsigned.ipa Payload); cp $T/Sitar-unsigned.ipa $R/dist/ios/
