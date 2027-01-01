// Novation のコントローラー。工場出荷時の CC 番号 → 音源のつまみ
// 出典: Novation 公式ガイド (Launch Control XL 3 / 3)、Spectrasonics Hardware Guide (Launchkey MK3 / MK4、Launch Control)
#pragma once
#include "params.h"
namespace st {
enum Dev : int { DV_NONE, DV_LK, DV_XL2, DV_XL3, DV_LC1, DV_LC3, DV_COUNT };
inline const char* const kDevNames[DV_COUNT] = {"", "Launchkey", "Launch Control XL（MK1/MK2）", "Launch Control XL 3", "Launch Control（初代）", "Launch Control 3"};
enum { B_PAD = 100, B_PATTERN = 108, B_CHIK = 113, B_TARAF = 114, B_ONE = 115 };   // ボタンの役目。上の段 = コード 1〜8、下の段 = 伴奏 5 種・チカーリー・共鳴弦・1本指コード
// よく使う 8 つ。DAW のクイックコントロールや機器のつまみ 1〜8 と同じ並び
inline const signed char kMain8[8] = {P_JAWARI, P_PLUCKPOS, P_HARDNESS, P_DECAY, P_TARAF, P_TARAF_DECAY, P_REVERB, P_VOLUME};
inline const signed char kMore8[8] = {P_RELEASE, P_NOISE, P_CHIKARI, P_BODY, P_WIDTH, P_VIBRATO, P_GLIDE, P_STRUMTIME};
inline const signed char kPlay8[8] = {P_ROOT, P_RAGA, P_JUST, P_MONO, P_CHORDMODE, P_CHORDTYPE, P_PATTERN, P_STRUMDIR};
inline const signed char kXl1[8] = {P_JAWARI, P_PLUCKPOS, P_HARDNESS, P_DECAY, P_TARAF_DECAY, P_VIBRATO, P_GLIDE, P_STRUMTIME};
inline const signed char kXl3[8] = {P_BEND, P_TUNE, -1, -1, -1, -1, -1, -1};
inline const signed char kXlF[8] = {P_VOLUME, P_TARAF, P_CHIKARI, P_BODY, P_NOISE, P_RELEASE, P_REVERB, P_WIDTH};
// DAW に見せる順番。番号 (ID) は変えないので、保存済みの曲はそのまま使える
inline const signed char kShowOrder[P_COUNT] = {P_JAWARI, P_PLUCKPOS, P_HARDNESS, P_DECAY, P_TARAF, P_TARAF_DECAY, P_REVERB, P_VOLUME, P_RELEASE, P_NOISE, P_CHIKARI, P_BODY, P_WIDTH, P_VIBRATO, P_GLIDE, P_STRUMTIME, P_ROOT, P_RAGA, P_JUST, P_MONO, P_CHORDMODE, P_CHORDTYPE, P_PATTERN, P_STRUMDIR, P_BEND, P_TUNE};

inline bool has(const char* s, const char* w) { for (; *s; s++) { int i = 0; for (; w[i]; i++) { int c = (unsigned char)s[i]; if (c >= 'A' && c <= 'Z') c += 32; if (c != w[i]) break; } if (!w[i]) return true; if (!s[i]) return false; } return false; }
// MIDI ポートの名前から機種を見分ける
inline int devOf(const char* n) {
    if (has(n, "launchkey") || has(n, "lkmk")) return DV_LK;
    if (has(n, "lcxl3") || has(n, "launch control xl 3") || has(n, "launch control xl mk3")) return DV_XL3;
    if (has(n, "launch control xl") || has(n, "lcxl")) return DV_XL2;
    if (has(n, "launch control 3") || has(n, "lc3") || has(n, "launch control mk3")) return DV_LC3;
    return has(n, "launch control") ? DV_LC1 : DV_NONE; }
// Launchkey と Launch Control 3 を一緒に使うときは、つまみが重ならないように分担する (Launchkey = よく使う 8 つ、Launch Control 3 = 残りの 16)
inline bool devPair(int mask) { return (mask >> DV_LK & 1) && (mask >> DV_LC3 & 1); }
// 戻り値: つまみの番号、ボタンの役目、または -1
inline int devCC(int dv, int c, bool pair = false) {
    auto in = [&](int lo) { return c >= lo && c < lo + 8; };
    switch (dv) {
    case DV_LK: return in(21) ? kMain8[c - 21] : in(71) ? kMore8[c - 71] : c == 79 ? (int)P_VOLUME : -1;
    case DV_XL2: return in(13) ? kXl1[c - 13] : in(29) ? kPlay8[c - 29] : in(49) ? kXl3[c - 49] : in(77) ? kXlF[c - 77] : -1;
    case DV_XL3: return in(5) ? kXlF[c - 5] : in(13) ? kXl1[c - 13] : in(21) ? kPlay8[c - 21] : in(29) ? kXl3[c - 29] : in(37) ? B_PAD + c - 37 : in(45) ? B_PATTERN + c - 45 : -1;
    case DV_LC1: return in(21) ? kMain8[c - 21] : in(41) ? kMore8[c - 41] : -1;
    case DV_LC3: return in(13) ? (pair ? kMore8 : kMain8)[c - 13] : in(21) ? (pair ? kPlay8 : kMore8)[c - 21] : in(37) ? B_PAD + c - 37 : -1;
    default: return -1; } }
// 音符を出すボタンとパッド
inline int devNote(int dv, int ch, int n) {
    if (dv == DV_LK && ch == 9 && n >= 36 && n < 52) { int q = (n - 36) / 4, k = (n - 36) % 4 + (q >= 2 ? 4 : 0); return (q & 1 ? B_PAD : B_PATTERN) + k; }   // ドラムモードのパッド。左下が 36
    if (dv == DV_XL2) { if (n >= 41 && n < 45) return B_PAD + n - 41; if (n >= 57 && n < 61) return B_PAD + 4 + n - 57; if (n >= 73 && n < 77) return B_PATTERN + n - 73; if (n >= 89 && n < 93) return B_PATTERN + 4 + n - 89; }
    return -1; }
// 機種が複数見つかっているとき (DAW 経由では どの機器から来たか分からない)。チャンネル 16 を使うのは第 3 世代だけ。
// Ableton Live はチャンネルをまとめるので (flat)、重なる番号は第 3 世代とみなす。Launchkey のつまみは Live のデバイス操作に使われ、ここには届かないのが普通
inline int devPick(int mask, int ch, int c, bool flat = false) { const bool pair = devPair(mask); int alt = -1; for (int d = 1; d < DV_COUNT; d++) if (mask >> d & 1) { int r = devCC(d, c, pair); if (r < 0) continue; if ((d == DV_XL3 || d == DV_LC3) == (ch == 15 || flat)) return r; if (alt < 0) alt = r; } return alt; }
inline int devCcOf(int dv, int param, bool pair = false) { for (int c = 0; c < 128; c++) if (devCC(dv, c, pair) == param) return c; return -1; }
} // namespace st
