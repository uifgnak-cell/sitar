# Mac / iPhone / iPad 版の作り方

Apple の決まりで、完成品を作るには Mac と Xcode が必要です。手元に Mac がなくても、GitHub が用意している Mac で自動的に作れます。

| できるもの | 使う場所 |
|---|---|
| `Sitar.app` | Mac 単体アプリ (macOS 11 以降、Apple シリコン / Intel) |
| `Sitar.component` (Audio Unit) | Logic Pro、GarageBand |
| `Sitar.vst3` | Cubase、Ableton Live など |
| iPhone / iPad アプリ (iOS 15 以降) | 単体で演奏 |
| 同アプリに入る AUv3 | iPhone / iPad の GarageBand、Logic Pro for iPad、Cubasis など |

## A. GitHub で作る (Mac は不要)

1. GitHub に空のリポジトリーを作り、このフォルダーの中身をすべて入れます。`.github` という隠しフォルダーも必要です。
2. 「Actions」タブに「Mac と iPhone 用のビルド」が出て、自動で始まります。
3. 終わったら、画面下の「Artifacts」から `Sitar-Mac` と `Sitar-iPhone` を受け取ります。

ここでは、演奏機能の試験、VST3 の公式検証、Audio Unit の検証 (`auval`)、Mac での起動、iPhone シミュレーターでの起動と画面の撮影も行います。
`sitar-debug.keystore` (Android 用の鍵) は公開しないでください。`.gitignore` で除外してあります。

## B. 手元の Mac で作る

    apple/fetch.sh       # 外部ライブラリーの取得
    apple/build-mac.sh   # dist/mac に Mac 版
    apple/build-ios.sh   # dist/ios に iPhone 版 (署名なし)

iPhone に入れるときは `apple/ios/Sitar.xcodeproj` を Xcode で開き、`Sitar` と `SitarAU` の両方で「Signing & Capabilities」の Team を選んで実行します。

## 入れ方

- `Sitar.app` → アプリケーション
- `Sitar.component` → `~/Library/Audio/Plug-Ins/Components`
- `Sitar.vst3` → `~/Library/Audio/Plug-Ins/VST3`

自動で作ったものは仮の署名なので、ダウンロードしたままでは macOS に止められます。次を一度だけ実行してください (場所は入れた所に合わせます)。

    xattr -dr com.apple.quarantine /Applications/Sitar.app ~/Library/Audio/Plug-Ins/Components/Sitar.component ~/Library/Audio/Plug-Ins/VST3/Sitar.vst3

Logic Pro / GarageBand では、ソフトウェア音源のトラックを作り、音源の一覧の「AU 音源」→「Sitar」を選びます。
iPhone の GarageBand では、アプリを一度開いてから、音源の「外部」→「Audio Unit 機能拡張」→「Sitar」を選びます。

## 署名について

- iPhone の実機に入れるには Apple の署名が必要です。
- 人に配る、または TestFlight / App Store に出すには、有料の Apple Developer Program が要ります。
- Mac 版も、警告なしで配るには Developer ID の署名と公証が要ります。`SIGN="Developer ID Application: 名前" apple/build-mac.sh` で署名できます。
