# Mac 版の作り方

Apple の決まりで、完成品を作るには Mac と Xcode が必要です。手元に Mac がなくても、GitHub が用意している Mac で自動的に作れます。

| できるもの | 使う場所 |
|---|---|
| `Sitar-<版>.dmg` | 下の 3 つをまとめて入れるインストーラー |
| `Sitar.app` | Mac 単体アプリ (macOS 11 以降、Apple シリコン / Intel) |
| `Sitar.component` (Audio Unit) | Logic Pro、GarageBand |
| `Sitar.vst3` | Cubase、Ableton Live など |

## A. GitHub で作る (Mac は不要)

1. GitHub に空のリポジトリーを作り、このフォルダーの中身をすべて入れます。`.github` という隠しフォルダーも必要です。
2. 「Actions」タブに「Mac 用のビルド」が出て、自動で始まります。
3. 終わったら、画面下の「Artifacts」から `Sitar-Mac-…` か、インストーラーだけの `Sitar-Installer-…` を受け取ります。どの Mac で作ったものでも同じです (GitHub へのログインが必要。中身はどれも Apple シリコン / Intel 両対応)。

ここでは、演奏機能の試験、VST3 の公式検証、Audio Unit の検証 (`auval`)、アプリの起動も行います。
`sitar-debug.keystore` (Android 用の鍵) は公開しないでください。`.gitignore` で除外してあります。

## B. 手元の Mac で作る

    apple/fetch.sh       # 外部ライブラリーの取得
    apple/build-mac.sh   # dist/mac に Mac 版
    apple/build-dmg.sh   # dist/mac にインストーラー (dmg)


## 入れ方

`Sitar-<版>.dmg` を開き、「Sitar インストーラー」を実行します。署名していないので最初は止められます。「システム設定」→「プライバシーとセキュリティ」→「このまま開く」で進めます。

インストーラーを使わずに入れる場合:

- `Sitar.app` → アプリケーション
- `Sitar.component` → `~/Library/Audio/Plug-Ins/Components`
- `Sitar.vst3` → `~/Library/Audio/Plug-Ins/VST3`

自動で作ったものは仮の署名なので、ダウンロードしたままでは macOS に止められます。次を一度だけ実行してください (場所は入れた所に合わせます)。

    xattr -dr com.apple.quarantine /Applications/Sitar.app ~/Library/Audio/Plug-Ins/Components/Sitar.component ~/Library/Audio/Plug-Ins/VST3/Sitar.vst3

Logic Pro / GarageBand では、ソフトウェア音源のトラックを作り、音源の一覧の「AU 音源」→「Sitar」を選びます。

## 署名について

- Mac 版も、警告なしで配るには Developer ID の署名と公証が要ります。`SIGN="Developer ID Application: 名前" apple/build-mac.sh` で署名できます。インストーラーは `SIGN_PKG="Developer ID Installer: 名前" apple/build-dmg.sh` です。
