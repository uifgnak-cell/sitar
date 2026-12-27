#pragma once
#include "base.h"
namespace st {
enum ParamId {
    P_VOLUME, P_JAWARI, P_PLUCKPOS, P_HARDNESS, P_DECAY, P_RELEASE, P_NOISE,
    P_TARAF, P_TARAF_DECAY, P_CHIKARI, P_BODY, P_REVERB, P_WIDTH,
    P_ROOT, P_RAGA, P_JUST, P_TUNE, P_BEND, P_MONO, P_GLIDE,
    P_CHORDMODE, P_CHORDTYPE, P_STRUMDIR, P_STRUMTIME, P_PATTERN, P_VIBRATO,
    P_COUNT
};
struct ParamDef { const char* key; const char* name; const char* unit; float lo, hi, def; int steps; const char* const* labels; };
inline const char* const kNoteNames[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
inline const char* const kRagaNames[] = {"ビラーワル","カリャーン","カマージ","バイラヴ","プールヴィー","マールワー","カーフィー","アーサーヴァリー","バイラヴィー","トーディー"};
inline const unsigned char kRaga[10][7] = {
    {0,2,4,5,7,9,11},{0,2,4,6,7,9,11},{0,2,4,5,7,9,10},{0,1,4,5,7,8,11},{0,1,4,6,7,8,11},
    {0,1,4,6,7,9,11},{0,2,3,5,7,9,10},{0,2,3,5,7,8,10},{0,1,3,5,7,8,10},{0,1,3,6,7,8,11}};
inline const char* const kOnOff[] = {"オフ","オン"};
inline const char* const kMono[] = {"和音","単音ミーンド"};
inline const char* const kTemper[] = {"平均律","純正律"};
inline const char* const kDirs[] = {"ダ（下）","ラ（上）","交互"};
inline const char* const kPatterns[] = {"一回","4分","8ビート","アルペジオ","ジャーラー"};
enum { CH_MAJ, CH_MIN, CH_5, CH_SUS4, CH_SUS2, CH_7, CH_M7, CH_MIN7, CH_ADD9, CH_6, CH_DIM, CH_AUG, CH_TYPES };
inline const char* const kChordTypes[] = {"メジャー","マイナー","5","sus4","sus2","7","maj7","m7","add9","6","dim","aug"};
inline const char* const kChordSuffix[] = {"","m","5","sus4","sus2","7","maj7","m7","add9","6","dim","aug"};
inline const signed char kChordNotes[CH_TYPES][6] = { // ルートからの半音。-1 で終わり
    {0,7,12,16,19,-1},{0,7,12,15,19,-1},{0,7,12,19,-1,0},{0,7,12,17,19,-1},{0,7,12,14,19,-1},{0,7,10,16,19,-1},
    {0,7,11,16,19,-1},{0,7,10,15,19,-1},{0,7,14,16,19,-1},{0,7,9,16,19,-1},{0,6,12,15,18,-1},{0,8,12,16,20,-1}};
inline const ParamDef kParams[P_COUNT] = {
    {"volume","音量","dB",-40,6,-6,0,nullptr},
    {"jawari","ジャワリ","%",0,100,55,0,nullptr},
    {"pluckpos","弾く位置","%",4,45,13,0,nullptr},
    {"hardness","ミズラブの硬さ","%",0,100,65,0,nullptr},
    {"decay","弦の伸び","%",0,100,55,0,nullptr},
    {"release","離した後の余韻","%",0,100,45,0,nullptr},
    {"noise","爪の音","%",0,100,35,0,nullptr},
    {"taraf","共鳴弦","%",0,100,50,0,nullptr},
    {"tarafdecay","共鳴の長さ","%",0,100,60,0,nullptr},
    {"chikari","チカーリー","%",0,100,55,0,nullptr},
    {"body","胴の響き","%",0,100,60,0,nullptr},
    {"reverb","残響","%",0,100,18,0,nullptr},
    {"width","広がり","%",0,100,60,0,nullptr},
    {"root","サの音","",0,11,0,11,kNoteNames},
    {"raga","共鳴弦の調弦","",0,9,0,9,kRagaNames},
    {"just","音律","",0,1,0,1,kTemper},
    {"tune","基準音 A","Hz",430,450,440,0,nullptr},
    {"bend","ベンド幅","半音",1,12,2,11,nullptr},
    {"mono","弾き方","",0,1,0,1,kMono},
    {"glide","ミーンドの速さ","ms",10,400,90,0,nullptr},
    {"chordmode","1本指コード","",0,1,0,1,kOnOff},
    {"chordtype","コードの種類","",0,CH_TYPES-1,0,CH_TYPES-1,kChordTypes},
    {"strumdir","ストローク","",0,2,0,2,kDirs},
    {"strumtime","ストロークの幅","ms",0,150,28,0,nullptr},
    {"pattern","伴奏の型","",0,4,0,4,kPatterns},
    {"vibrato","揺れの速さ","Hz",2,9,5.2f,0,nullptr},
};
inline float paramNorm(int i, float v) { return clampv((v - kParams[i].lo) / (kParams[i].hi - kParams[i].lo), 0.f, 1.f); }
inline float paramFromNorm(int i, float n) {
    const ParamDef& p = kParams[i]; n = clampv(n, 0.f, 1.f);
    if (p.steps) return p.lo + floorf(n * (float)p.steps + .5f);
    return p.lo + n * (p.hi - p.lo);
}
inline void paramText(int i, float v, char* o, int n) {
    const ParamDef& p = kParams[i];
    if (p.labels) snprintf(o, (size_t)n, "%s", p.labels[clampv((int)(v + .5f), 0, p.steps)]);
    else if (i == P_VOLUME || i == P_TUNE || i == P_VIBRATO) snprintf(o, (size_t)n, "%.1f %s", (double)v, p.unit);
    else snprintf(o, (size_t)n, "%d %s", (int)(v + .5f), p.unit);
}
struct Preset { const char* name; float jaw, pos, hard, dec, rel, noise, taraf, tdec, chik, body, rev, width; };
inline const Preset kPresets[] = {
    {"標準のシタール",55,13,65,55,45,35,50,60,55,60,18,60},
    {"カルジ（深い低音）",40,18,50,75,60,28,60,75,45,80,22,60},
    {"ガーヤキー（歌う）",32,20,42,85,70,20,65,80,40,65,26,65},
    {"明るいジャワリ",88,8,85,60,45,45,48,55,65,45,14,60},
    {"閉じたジャワリ",8,16,45,55,45,25,45,60,45,70,18,55},
    {"共鳴のアーラープ",50,15,55,90,90,22,95,95,50,65,45,90},
    {"乾いたスタジオ",60,12,70,50,30,45,22,35,50,45,0,30},
    {"60年代ポップ",75,9,90,42,28,60,30,45,40,35,30,40},
};
constexpr int kPresetCount = sizeof(kPresets) / sizeof(kPresets[0]);
inline void applyPreset(int k, float* p) {
    const Preset& s = kPresets[k];
    const int id[12] = {P_JAWARI,P_PLUCKPOS,P_HARDNESS,P_DECAY,P_RELEASE,P_NOISE,P_TARAF,P_TARAF_DECAY,P_CHIKARI,P_BODY,P_REVERB,P_WIDTH};
    for (int i = 0; i < 12; i++) storef(p[id[i]], (&s.jaw)[i]);
}
} // namespace st
