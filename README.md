# Sitar 1.2.0

シタールの弦・駒・共鳴弦・胴を計算で再現する音源です。録音素材は使っていません。

## 入れ方

以前の版の `Sitar Ongen.vst3` が入っている場合は、先に削除してください（中身は同じプラグインです）。

**Windows (64bit、Windows 10 以降)**
- アプリ：`SitarOngen.exe` を実行します。
- VST3：`Sitar.vst3` フォルダーを丸ごと `C:\Program Files\Common Files\VST3` に置き、DAW でプラグインを再スキャンします。
- 署名がないため、初回に「WindowsによってPCが保護されました」と出ることがあります。「詳細情報」→「実行」で起動します。

**Linux (x86_64、glibc 2.35 以降（Ubuntu 22.04 など）、X11 または XWayland)**
- アプリ：`./sitar-ongen` を実行します。ファイル選択には zenity か kdialog を使います。
- VST3：`Sitar.vst3` を `~/.vst3` に置きます。

**Android (6.0 以降、64bit)**
- `SitarOngen.apk` を開いて入れます。「提供元不明のアプリ」の許可が必要です。
- Android には VST の仕組みがないため、アプリのみです。

**Mac**
- `apple/README.md` を見てください（Logic Pro と GarageBand 用の Audio Unit を含みます）。

## テンポ

上の「♩=」の数字を押すと、テンキーで BPM を入力できます（20〜400、小数第1位まで）。パソコンのアプリではキーボードでも打てます（Enter で決定、Esc で取り消し）。ドラッグでも変えられます。DAW や MIDI クロックに合わせている間は変えられません。

## 演奏

- 棹：フレットに触れると鳴ります。縦に引くとミーンド（最大5半音）、横に滑らせるとガシート（スライド）です。
- 鍵盤：下のほうを押すほど強く鳴ります。パソコンでは `ZSXDCVGBHNJM` と `Q2W3ER5T6Y7U` でも弾けます。スペースで再生・停止。
- 「単音」にすると、押さえたまま次の音を弾いたとき弦を引く音になります。
- つまみは上下にドラッグ。ダブルクリックで初期値に戻ります。

## コード

8つのパッドにコードを割り当てます。パッドを選んで右側でルートと種類を変えます。
伴奏の型：一回 / 4分 / 8ビート / アルペジオ / ジャーラー。
「1本指コード」をオンにすると、鍵盤や外部MIDIの1音がコードになります。コードの種類は、選択中のパッドの種類と同じです。

## 曲

- MIDI の読み込み（形式0・1・2）と書き出し（形式1、960分解能）。
- 赤いボタンで録音。重ねて録音でき、1回ごとに1トラックになります。
- 音声は WAV。44.1 / 48 / 96kHz、16 / 24 / 32bit。最長20分。
- MIDI のチャンネル10（ドラム）は、読み込んだとき自動でオフになります。

## 音符の編集

「曲」タブの「音符を編集」、またはトラックの「編集」で開きます。

- **選ぶ**：音符をドラッグすると移動、右端をドラッグすると長さの変更。何もない所からドラッグすると範囲選択で、選んだ音符はまとめて動かせます。
- **描く**：押した所に音符が入り、そのまま右へ引くと長くなります。
- **消す**：触れた音符を消します。パソコンでは右クリックでも消せます。
- 「1/16」などで揃える細かさ、－／＋で拡大率、「強さ」で選んだ音符の強さを変えます。
- 左の鍵盤列を上下にドラッグ、または下の帯をドラッグすると表示が動きます。Android では2本指でも移動・拡大できます。
- パソコンのアプリ：Delete で消去、Ctrl+Z / Ctrl+Y で戻す・やり直す、Ctrl+A ですべて選択。（プラグインでは画面のボタンを使います）
- ミーンド（ベンド）は、音符を動かすと一緒に動きます。

## MIDI機器とMIDIラーン

- つないだ機器は自動で認識します（「連携」タブの「MIDI入力」が「すべて受ける」のとき）。つなぎ外しは画面に表示され、信号が届くと「連携」タブのランプが光ります。
- 「音色」タブの「MIDIラーン」を押し、つまみを選んで、機器のつまみを動かすと割り当てられます。割り当ては保存されます。
- 使えない CC：0、6、32、38、64、98〜101、120 以降。
- VST3 では、CC をプラグインに送る DAW で使えます。

## Novation の自動割り当て

Launchkey (MK3 / MK4 / Mini)、Launch Control XL (MK1 / MK2 / 3)、Launch Control (初代 / 3) は、つなぐだけでつまみが割り当てられます。機器は工場出荷時のモードで使います。

- Launchkey：Shift＋パッド「Custom 1」。Launch Control XL 3：Mode＋16。Launch Control 3：Mode＋8。Launch Control XL MK1/MK2 と初代：User＋1。
- 機種は「連携」タブの「Novation」で選び直せます。番号は「MIDIラーン」で見られ、自分の割り当てが優先されます。
- 割り当て表はマニュアルの9章と `core/novation.h` にあります。

## MIDI ファイルの受け渡し (Windows)

`.mid` はアプリにもプラグインの画面にも落とせます。「曲」タブの「MIDIを書き出す／ドラッグ」をつかんで DAW のトラックへ引っぱると、演奏を渡せます。Mac と Linux ではファイルに保存してから読み込みます。

## VST3 からの MIDI 出力

「連携」タブの「DAWへ送るMIDI」で、送らない／コードだけ／演奏と曲もすべて、を選びます。
DAW 側で別の MIDI トラックを作り、その入力に Sitar の MIDI 出力を選んで録音します。VST3 の MIDI 出力を受けられない DAW もあります。その場合は「曲」で録音して MIDI を書き出してください。
ジャーラーのチカーリーはノート C1(24) として送られます。

## 連携

- **VST3**：DAW の再生位置とテンポに合わせて、プラグイン内の曲も再生できます。
- **MIDI**：入出力の機器を選べます。Linux と Android では、他のアプリから見える仮想ポートも出ます。Windows でアプリ同士をつなぐには loopMIDI などの仮想ケーブルが必要です。MIDIクロック（スタート・ストップ・テンポ）を受けて同期できます。
- **OSC (UDP)**：受信 9000、送信 9001。

| アドレス | 値 |
|---|---|
| `/sitar/note` | 音番号、強さ(0〜1) |
| `/sitar/noteoff` | 音番号 |
| `/sitar/bend` | 半音 (-12〜12) |
| `/sitar/chord` | ルート(0〜11 または音番号)、種類(0〜11)、強さ |
| `/sitar/chordoff` `/sitar/chikari` `/sitar/taraf` | |
| `/sitar/play` `/sitar/stop` `/sitar/panic` | |
| `/sitar/tempo` | BPM |
| `/sitar/param/名前` | 実際の値。名前は `core/params.h` の最初の列 |

外部 MIDI：C1(24)=チカーリー、D1(26)=共鳴弦、CC1=揺れ、CC64=サステイン、ピッチベンド=ミーンド。

## ビルド

Ubuntu 24.04 で確認しています。`THIRD` に vst3sdk（base、pluginterfaces、public.sdk）と miniaudio を置きます。

    apt install g++ g++-mingw-w64-x86-64-posix libx11-dev libasound2-dev clang lld aapt dalvik-exchange zipalign apksigner libandroid-23-java default-jdk
    THIRD=/path/to/third ./build.sh all

APK は `sitar-debug.keystore`（なければ自動作成）で署名します。更新版を上書きするには同じ鍵が必要です。公開配布するときは自分の鍵に替えてください。

## 使用しているもの

VST 3 SDK (MIT, Steinberg Media Technologies GmbH) / miniaudio (MIT-0) / stb_truetype (MIT) / AudioUnitSDK (Apache 2.0, Apple。Mac の Audio Unit のみ) / Noto Sans CJK JP (SIL OFL 1.1)

VST は Steinberg Media Technologies GmbH の商標です。
