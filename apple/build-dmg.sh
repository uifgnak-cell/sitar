#!/bin/bash
# dist/mac の Sitar.app / Sitar.component / Sitar.vst3 から、インストーラー入りの dist/mac/Sitar-<版>.dmg を作る (build-mac.sh の後に実行)
# SIGN_PKG に "Developer ID Installer: 名前" を入れると、インストーラーにも署名する
set -euo pipefail; cd "$(dirname "$0")/.."; D=dist/mac; I=apple/installer; W=out/pkg
VER=$(sed -n 's/.*<key>CFBundleShortVersionString<\/key><string>\([^<]*\).*/\1/p' apple/Info-mac.plist | head -1); [ -n "$VER" ]
rm -rf "$W"; mkdir -p "$W/parts" "$W/dmg"
# 1 部品 = 1 パッケージ。BundleIsRelocatable を切り、別の場所にある古い Sitar.app へ入ってしまうのを防ぐ
part() { local id=$1 b=$2 to=$3 s="$W/root-$1"; [ -f "$D/$b/Contents/MacOS/Sitar" ] || { echo "$b がありません"; exit 1; }
  mkdir -p "$s"; ditto "$D/$b" "$s/$b"; codesign --verify --strict "$s/$b"
  pkgbuild --analyze --root "$s" "$W/$id.plist" >/dev/null; plutil -replace 0.BundleIsRelocatable -bool NO "$W/$id.plist"
  if [ -d "$I/scripts-$id" ]; then set -- --scripts "$I/scripts-$id"; else set --; fi
  pkgbuild --root "$s" --component-plist "$W/$id.plist" --identifier "jp.sitar.ongen.pkg.$id" --version "$VER" --install-location "$to" --ownership recommended ${1+"$@"} "$W/parts/$id.pkg"; }
part app Sitar.app /Applications
part au Sitar.component /Library/Audio/Plug-Ins/Components
part vst3 Sitar.vst3 /Library/Audio/Plug-Ins/VST3
sed "s/@VER@/$VER/g" $I/distribution.xml > "$W/distribution.xml"
productbuild --distribution "$W/distribution.xml" --resources $I/resources --package-path "$W/parts" "$W/plain.pkg"
if [ -n "${SIGN_PKG:-}" ]; then productsign --sign "$SIGN_PKG" "$W/plain.pkg" "$W/dmg/Sitar インストーラー.pkg"; else cp "$W/plain.pkg" "$W/dmg/Sitar インストーラー.pkg"; fi
cp $I/readme.txt "$W/dmg/はじめにお読みください.txt"; mkdir "$W/dmg/ライセンス"; cp licenses/*.txt "$W/dmg/ライセンス/"
for i in 1 2 3; do hdiutil create -volname "Sitar $VER" -srcfolder "$W/dmg" -fs HFS+ -format UDZO -imagekey zlib-level=9 -ov "$D/Sitar-$VER.dmg" && break; [ $i = 3 ] && exit 1; sleep 5; done   # 混んでいると「使用中」で失敗することがある
hdiutil verify "$D/Sitar-$VER.dmg"; ls -l "$D/Sitar-$VER.dmg"
