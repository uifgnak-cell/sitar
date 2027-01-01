// 音声スレッド側の本体: 音源 + コード伴奏 + シーケンサー + 録音 + 外部同期
#pragma once
#include "engine.h"
#include "song.h"
#include "novation.h"
namespace st {
enum CmdType : unsigned char { C_MIDI, C_NOTE, C_NOTEOFF, C_BEND, C_CHORD, C_CHORDOFF, C_CHIK, C_TARAF, C_PLAY, C_STOP, C_SEEK, C_REC, C_PANIC, C_SONG, C_TEMPO };
struct Cmd { CmdType t; unsigned char a, b, c; float f; int i; void* p; };
inline Cmd mk(CmdType t, int a = 0, int b = 0, int c = 0, float f = 0, int i = 0, void* p = nullptr) { return Cmd{t, (unsigned char)a, (unsigned char)b, (unsigned char)c, f, i, p}; }
struct HostTime { bool valid = false, playing = false; double ppq = 0; float bpm = 120; };
constexpr int kChordChan = 40, kTouchChan = 32;
struct OutMsg { unsigned char st, d1, d2, src; double t; };   // src 0 コード 1 演奏 2 曲。t はサンプル位置
struct RecMsg { int tick; unsigned char st, d1, d2; };

struct Pad { unsigned char root, type; };
struct Core {
    Engine e;
    Ring<Cmd, 512> ui, midi, net;
    Ring<OutMsg, 1024> out;            // MIDI/OSC 送信用
    Ring<RecMsg, 4096> rec;            // 録音 → 画面側で曲に追加
    Ring<void*, 64> trash;             // 使い終わった曲の返却
    Song* song = nullptr;
    float rate = 1, freeBpm = 100;     // rate: 曲のテンポに対する倍率
    bool playing = false, recording = false, wantLoop = false, metro = false, followHost = true, followClock = false, sendOut = false;
    double pos = 0; int idx = 0;
    float seqRange[16]; int rpn[48];
    float dispPos = 0; int dispPlay = 0; float dispBpm = 100;
    unsigned char lit[128];            // 鍵盤・棹の点灯用
    // コード
    struct Pend { int at; unsigned char note; float vel; };
    Pend pend[64]; int np = 0;
    struct { bool on = false; int id = 0, n = 0, step = 0; int notes[6]; float vel = 1; double next = 0; bool up = false; bool act[128]; } cho;
    // メトロノーム
    float clk = 0, clkPh = 0, clkF = 0;
    bool hostWas = false; double hostNext = 0; bool offline = false;
    int clkCount = 0; double clkSamp = 0, clkLast = 0, now = 0; int clkN = 0;

    unsigned char outOn[16][128];      // 外へ送って、まだ止めていない音 (src + 1)
    int curAt = 0; unsigned char outMode = 1;   // プラグインの MIDI 出力 0 なし 1 コードだけ 2 すべて
    signed char ccMap[128]; int lastCC = -1; bool learning = false;
    // Novation の自動割り当て。devSel 0 自動 1 使わない 2〜 機種を固定
    Pad pads[8] = {{0, CH_MAJ}, {9, CH_MIN}, {5, CH_MAJ}, {7, CH_7}, {2, CH_MIN}, {4, CH_MIN}, {0, CH_ADD9}, {7, CH_SUS4}};
    int devSel = 0, devFound = 0; bool flat = false; signed char btnPad = -1; unsigned char touched[P_COUNT] = {};
    int devMask(int dev) const { int s = __atomic_load_n(&devSel, __ATOMIC_RELAXED); return s == 1 ? 0 : s >= 2 ? 1 << (s - 1) : dev >= 0 ? (dev ? 1 << dev : 0) : __atomic_load_n(&devFound, __ATOMIC_RELAXED); }
    void ctlSet(int id, float v) { storef(e.p[id], v); __atomic_store_n(&touched[id], (unsigned char)1, __ATOMIC_RELEASE); }
    void button(int b, bool dn, float vel) {
        if (b < B_PATTERN) { int i = b - B_PAD; if (dn) { int r = pads[i].root; chordOn(9100 + i, r + (r >= 9 ? 36 : 48), pads[i].type, vel); btnPad = (signed char)i; } else { chordOff(9100 + i); if (btnPad == i) btnPad = -1; } }
        else if (!dn) return; else if (b < B_CHIK) ctlSet(P_PATTERN, (float)(b - B_PATTERN));
        else if (b < B_ONE) { int n = b == B_CHIK ? 24 : 26; playNote(n, vel, kChordChan); stopNote(n, kChordChan); }
        else ctlSet(P_CHORDMODE, e.p[P_CHORDMODE] > .5f ? 0.f : 1.f); }
    // 自動割り当てで使ったら true。dev: 0 以上 = どの機種から来たか、-1 = 不明 (DAW 経由)
    bool novation(int h, int ch, int d1, int d2, int dev) {
        int m = devMask(dev); if (!m) return false;
        if (h == 0xB0) { if (learning || (d1 < 120 && ccMap[d1] >= 0)) return false; if (dev < 0 && ch != 15 && (m & (1 << DV_LC3 | 1 << DV_XL3)) && d1 >= 13 && d1 < 21 && !(m >> DV_XL2 & 1)) flat = true;   // 第 3 世代の信号がチャンネル 16 以外で届いた = まとめられている
            int r = dev > 0 && !(devSel >= 2) ? devCC(dev, d1, devPair(__atomic_load_n(&devFound, __ATOMIC_RELAXED))) : devPick(m, ch, d1, flat); if (r < 0) return false; if (r >= B_PAD) button(r, d2 > 0, .85f); else ctlSet(r, paramFromNorm(r, d2 / 127.f)); return true; }
        if (h != 0x90 && h != 0x80) return false; for (int d = 1; d < DV_COUNT; d++) if (m >> d & 1) { if (d == DV_XL2 && dev != d) continue;   // 音符のボタンは、機器と直接つながっているときだけ
            int r = devNote(d, ch, d1); if (r >= 0) { button(r, h == 0x90 && d2, d2 / 127.f); return true; } } return false; }
    static bool ccOk(int c) { return c < 120 && c != 0 && c != 6 && c != 32 && c != 38 && c != 64 && !(c >= 98 && c <= 101); }
    Core() { memset(outOn, 0, sizeof outOn); memset(ccMap, -1, sizeof ccMap); memset(lit, 0, sizeof lit); memset(cho.act, 0, sizeof cho.act); chanReset(); }
    void chanReset() { for (int i = 0; i < 16; i++) seqRange[i] = -1; for (int i = 0; i < 48; i++) rpn[i] = 0x3FFF; }

    float bpm() const { return song ? song->bpmAt(pos) * rate : freeBpm; }
    // 外へ出る演奏イベントを記録・送信
    void report(int st, int d1, int d2, int src) {
        int h = st & 0xF0;
        if (h == 0x90 && d2) { lit[d1] = (unsigned char)tmin(255, lit[d1] + 1); } else if (h == 0x80 || h == 0x90) { if (lit[d1]) lit[d1]--; }
        if (sendOut) { unsigned char& o = outOn[st & 15][d1 & 127]; if (h == 0x90 && d2) o = (unsigned char)(src + 1); else if (h == 0x80 || h == 0x90) { src = o ? o - 1 : src; o = 0; } out.push(OutMsg{(unsigned char)st, (unsigned char)d1, (unsigned char)d2, (unsigned char)src, now + curAt}); }
    }
    void releaseOut(int src) { for (int c = 0; c < 16; c++) for (int n = 0; n < 128; n++) if (outOn[c][n] && (src < 0 || outOn[c][n] == src + 1)) { out.push(OutMsg{(unsigned char)(0x80 | c), (unsigned char)n, 0, (unsigned char)(outOn[c][n] - 1), now + curAt}); outOn[c][n] = 0; } }
    void capture(int st, int d1, int d2) { if (recording && playing) rec.push(RecMsg{(int)pos, (unsigned char)st, (unsigned char)d1, (unsigned char)d2}); }
    static int outChan(int chan) { return chan >= kChordChan ? 5 : chan >= kTouchChan ? (chan - kTouchChan) & 7 : chan & 15; }
    void live(int st, int d1, int d2, int chan) { int s = st | outChan(chan); report(s, d1, d2, chan == kChordChan ? 0 : 1); capture(s, d1, d2); }
    void playNote(int note, float vel, int chan) { note = clampv(note, 0, 127); e.noteOn(note, vel, chan); live(0x90, note, clampv((int)(vel * 127 + .5f), 1, 127), chan); }
    void stopNote(int note, int chan) { note = clampv(note, 0, 127); e.noteOff(note, chan); live(0x80, note, 0, chan); }
    void setBend(int chan, float semi) { e.bend[chan] = semi; int v = clampv((int)(8192 + semi / 12.f * 8191), 0, 16383); live(0xE0, v & 127, v >> 7, chan); }

    // ---- コード ----
    void chordOn(int id, int root, int type, float vel) {
        chordStop();
        cho.on = true; cho.id = id; cho.vel = vel; cho.step = 0; cho.next = 0; cho.n = 0;
        const signed char* k = kChordNotes[clampv(type, 0, CH_TYPES - 1)];
        for (int i = 0; i < 6 && k[i] >= 0; i++) cho.notes[cho.n++] = clampv(root + k[i], 28, 100);
    }
    void chordStop() { cho.on = false; np = 0; for (int i = 0; i < 128; i++) if (cho.act[i]) { cho.act[i] = false; stopNote(i, kChordChan); } }
    void chordOff(int id) { if (cho.on && cho.id == id) chordStop(); }
    void put(int at, int note, float vel) { if (np < 64) pend[np++] = Pend{at, (unsigned char)note, clampv(vel, .05f, 1.f)}; }
    void strum(int at, bool up, float vel) {
        int w = (int)(e.p[P_STRUMTIME] * .001f * e.fs), n = cho.n;
        for (int i = 0; i < n; i++) put(at + (n > 1 ? w * i / (n - 1) : 0), cho.notes[up ? n - 1 - i : i], vel * (up ? .82f : 1.f) * (1 - .05f * i));
    }
    void chordTick(int n) { // このブロックで鳴らすストロークを積む
        if (cho.on) while (cho.next < n) {
            int at = (int)cho.next, pat = (int)e.p[P_PATTERN], dir = (int)e.p[P_STRUMDIR];
            double q = e.fs * 60.0 / clampv(bpm(), 20.f, 400.f);
            if (pat == 0) { bool u = dir == 1 || (dir == 2 && cho.up); cho.up = !cho.up; strum(at, u, cho.vel); cho.next = 1e18; }
            else if (pat == 1) { strum(at, dir == 1 || (dir == 2 && (cho.step & 1)), cho.vel * (cho.step % 4 ? .85f : 1)); cho.next += q; }
            else if (pat == 2) { static const signed char g[8] = {2, 0, 2, 1, 0, 1, 2, 1}; int s = g[cho.step & 7]; if (s) strum(at, s == 1, cho.vel * ((cho.step & 3) ? .8f : 1)); cho.next += q / 2; }
            else if (pat == 3) { int m = cho.n * 2 - 2, k = m > 0 ? cho.step % m : 0; if (k >= cho.n) k = m - k; put(at, cho.notes[k], cho.vel * (cho.step % 4 ? .8f : 1)); cho.next += q / 2; }
            else { static const unsigned char mel[4] = {2, 1, 3, 1}; int s = cho.step & 3; if (s == 0) put(at, cho.notes[mel[(cho.step >> 2) & 3] % cho.n], cho.vel); else put(at, 24, cho.vel * (s == 1 ? .75f : .6f)); cho.next += q / 4; }
            cho.step++;
        }
        if (cho.on && cho.next < 1e17) cho.next -= n;
    }
    // ---- 入力 ----
    void liveNote(int note, float vel, int chan) { if (e.p[P_CHORDMODE] > .5f && note != 24 && note != 26) chordOn(note, note, (int)e.p[P_CHORDTYPE], vel); else playNote(note, vel, chan); }
    void liveOff(int note, int chan) { if (cho.on && cho.id == note) chordOff(note); stopNoteIf(note, chan); }
    void stopNoteIf(int note, int chan) { stopNote(note, chan); }
    void cc(int chan, int c, int v, bool seq) {
        if (c == 1) e.mod[chan] = v / 127.f; else if (c == 64) e.setPedal(v >= 64, chan);
        else if (c == 101) rpn[chan] = (rpn[chan] & 127) | v << 7; else if (c == 100) rpn[chan] = (rpn[chan] & ~127) | v;
        else if (c == 6 && rpn[chan] == 0) { if (chan < 16) { if (seq) seqRange[chan] = (float)v; } }
        else if (c == 120 || c == 123) e.allOff(c == 120, chan, chan + 1);
    }
    // chan 0-15: 曲, 16-31: 外部 MIDI
    void midiMsg(int st, int d1, int d2, int base, bool seq, int dev = -1) {
        int h = st & 0xF0, c = (st & 15) + base; if (!seq && novation(h, st & 15, d1, d2, dev)) return;
        if (h == 0x90 && d2) { if (seq) { e.noteOn(d1, d2 / 127.f, c); report(st, d1, d2, 2); } else liveNote(d1, d2 / 127.f, c); }
        else if (h == 0x80 || h == 0x90) { if (seq) { e.noteOff(d1, c); report(st, d1, 0, 2); } else liveOff(d1, c); }
        else {
            if (h == 0xE0) { float r = seq && seqRange[c & 15] > 0 ? seqRange[c & 15] : e.p[P_BEND]; e.bend[c] = ((d2 << 7 | d1) - 8192) / 8192.f * r; if (!seq) { int v = clampv((int)(8192 + e.bend[c] / 12.f * 8191), 0, 16383); live(0xE0, v & 127, v >> 7, c & 15); } else report(st, d1, d2, 2); }
            else if (h == 0xB0 && !seq && (learning || ccMap[d1] >= 0) && ccOk(d1)) { __atomic_store_n(&lastCC, d1, __ATOMIC_RELAXED); if (!learning) ctlSet(ccMap[d1], paramFromNorm(ccMap[d1], d2 / 127.f)); }
            else if (h == 0xB0) { cc(c, d1, d2, seq); if (seq) report(st, d1, d2, 2); else live(0xB0, d1, d2, c & 15); }
        }
    }
    void clockMsg(int b) {
        if (!followClock) return;
        if (b == 0xF8) { double t = now; if (clkN > 0) { double d = t - clkSamp; if (d > e.fs * .25) clkN = 0; }
            if (clkN == 0) { clkLast = t; clkN = 1; clkCount = 0; } else if (++clkCount >= 24) { float b2 = (float)(60.0 * e.fs / (t - clkLast)); clkLast = t; clkCount = 0; if (b2 > 20 && b2 < 400) setBpm(b2); }
            clkSamp = t; }
        else if (b == 0xFA) { seek(0); playing = true; } else if (b == 0xFB) playing = true; else if (b == 0xFC) stop();
    }
    void setBpm(float b) { if (song) rate = clampv(b, 20.f, 400.f) / song->tempo[0].bpm; freeBpm = b; }
    void seqOff() { releaseOut(2); e.allOff(false, 0, 16); for (int i = 0; i < 16; i++) e.bend[i] = e.mod[i] = 0; memset(lit, 0, sizeof lit); }
    void seek(double t) { // 途中から始めてもベンド等が正しいように遡って適用
        seqOff(); pos = t; idx = 0; for (int i = 0; i < 16; i++) seqRange[i] = -1; if (!song) return;
        while (idx < song->ev.n && song->ev[idx].tick < t) { const Ev& v = song->ev[idx++]; int h = v.st & 0xF0; if ((h == 0xB0 || h == 0xE0) && on(v)) midiMsg(v.st, v.d1, v.d2, 0, true); }
    }
    bool on(const Ev& v) const { return v.tr < song->tr.n && song->tr[v.tr].on; }
    void stop() { playing = false; recording = false; seqOff(); }
    void run(const Cmd& c) {
        switch (c.t) {
        case C_MIDI: if (c.a >= 0xF8) clockMsg(c.a); else midiMsg(c.a, c.b, c.c, 16, false, c.i); break;
        case C_NOTE: liveNote(c.a, c.f, c.c); break;
        case C_NOTEOFF: liveOff(c.a, c.c); break;
        case C_BEND: setBend(c.c, c.f); break;
        case C_CHORD: chordOn(c.i, c.a, c.b, c.f); break;
        case C_CHORDOFF: chordOff(c.i); break;
        case C_CHIK: playNote(24, c.f, kChordChan); stopNote(24, kChordChan); break;
        case C_TARAF: playNote(26, c.f, kChordChan); stopNote(26, kChordChan); break;
        case C_PLAY: if (song && !c.a && pos >= song->endTick() && !recording) seek(0); else if (!playing) seek(pos); playing = true; break;
        case C_STOP: stop(); break;
        case C_SEEK: seek(c.f); break;
        case C_REC: recording = c.a; if (c.a) { if (!playing) seek(pos); playing = true; } break;
        case C_PANIC: chordStop(); releaseOut(-1); e.allOff(true); for (int i = 0; i < kChans; i++) e.bend[i] = e.mod[i] = 0; memset(lit, 0, sizeof lit); break;
        case C_SONG: { Song* o = song; float b = bpm(); song = (Song*)c.p; rate = c.f > 0 ? c.f : b / song->tempo[0].bpm; if (o) trash.push(o); double p0 = pos; bool k = c.a; if (!k) { playing = false; recording = false; } seek(k ? p0 : 0); break; }
        case C_TEMPO: setBpm(c.f); break;
        }
    }
    void drain() { Cmd c; while (ui.pop(c)) run(c); while (midi.pop(c)) run(c); while (net.pop(c)) run(c); }
    void process(float* L, float* R, int n, const HostTime* ht = nullptr) {
        drain();
        bool host = ht && ht->valid && followHost;
        if (host) {
            setBpmHost(ht->bpm);
            if (ht->playing) { if (!hostWas || fabs(ht->ppq - hostNext) > .02) seek(ht->ppq * PPQ); playing = true; }
            else if (hostWas) stop();
            hostWas = ht->playing; hostNext = ht->ppq + n / (double)e.fs * ht->bpm / 60.0;
        }
        int done = 0;
        while (done < n) {
            int m = tmin(n - done, 64);
            seg(L + done, R + done, m, host); done += m; now += m;
        }
        storef(dispPos, (float)pos); dispPlay = playing; storef(dispBpm, bpm());
    }
    float hostBpm = 0; void setBpmHost(float b) { freeBpm = b; hostBpm = b; }
    void seg(float* L, float* R, int n, bool host) {
        // 区間内のイベントで分割して正確な位置で鳴らす
        double tps = (host && hostBpm > 0 ? hostBpm : bpm()) * PPQ / 60.0 / e.fs;
        chordTick(n);
        int at = 0; double clickAt = -1; bool acc = false;
        if (playing && metro && !offline) { double q = ceil(pos / PPQ - 1e-9) * PPQ; if (q < pos + n * tps) { clickAt = (q - pos) / tps; acc = ((long)(q / PPQ + .5)) % 4 == 0; } }
        double p0 = pos;
        while (at < n) {
            int nx = n; curAt = at;
            for (int i = 0; i < np;) { if (pend[i].at <= at) { Pend q = pend[i]; pend[i] = pend[--np]; fire(q); i = 0; } else { nx = tmin(nx, pend[i].at); i++; } }
            if (playing && song) while (idx < song->ev.n) {
                const Ev& v = song->ev[idx]; int s = (int)((v.tick - p0) / tps); if (s >= n) break;
                if (s > at) { nx = tmin(nx, s); break; }
                pos = p0 + at * tps; if (on(v)) midiMsg(v.st, v.d1, v.d2, 0, true); idx++;
            }
            e.render(L + at, R + at, nx - at); at = nx;
            if (playing) pos = p0 + at * tps;
        }
        curAt = 0; for (int i = 0; i < np; i++) pend[i].at -= n;
        if (clickAt >= 0) { clk = acc ? .35f : .22f; clkPh = 0; clkF = acc ? 1760.f : 1175.f; }
        if (clk > 1e-4f) for (int i = 0; i < n; i++) { if (clickAt > i) continue; float s = sinf(clkPh) * clk; clkPh += 2 * kPi * clkF / e.fs; clk *= 1 - 90.f / e.fs; L[i] += s; R[i] += s; }
        if (playing && song && !recording && !host && song->ev.n && pos >= song->endTick() + 1) { if (wantLoop) { int len = ((song->endTick() + PPQ * 4 - 1) / (PPQ * 4)) * PPQ * 4; if (pos >= len) seek(0); } else { playing = false; seqOff(); } }
    }
    void fire(const Pend& q) { if (cho.act[q.note]) stopNote(q.note, kChordChan); cho.act[q.note] = true; playNote(q.note, q.vel, kChordChan); }
};

// ---- WAV ----
inline void le(Vec<unsigned char>& o, unsigned v, int k) { for (int i = 0; i < k; i++) o.push((unsigned char)(v >> (8 * i))); }
inline bool makeWav(const Vec<float>& x, int sr, int bits, bool normalize, Vec<unsigned char>& o) {
    float g = 1, pk = 0; for (int i = 0; i < x.n; i++) pk = tmax(pk, fabsf(x[i]));
    if (normalize && pk > 1e-5f) g = .8913f / pk;    // -1 dBFS
    int B = bits / 8, dn = x.n * B; o.clear(); if (!o.reserve(dn + 64)) return false;
    o.append((const unsigned char*)"RIFF", 4); le(o, (unsigned)(36 + dn + (bits == 32 ? 12 : 0)), 4); o.append((const unsigned char*)"WAVEfmt ", 8);
    le(o, 16, 4); le(o, bits == 32 ? 3 : 1, 2); le(o, 2, 2); le(o, (unsigned)sr, 4); le(o, (unsigned)(sr * 2 * B), 4); le(o, (unsigned)(2 * B), 2); le(o, (unsigned)bits, 2);
    if (bits == 32) { o.append((const unsigned char*)"fact", 4); le(o, 4, 4); le(o, (unsigned)(x.n / 2), 4); }
    o.append((const unsigned char*)"data", 4); le(o, (unsigned)dn, 4);
    Rng r; unsigned char* d = o.d + o.n;
    for (int i = 0; i < x.n; i++) {
        float v = x[i] * g;
        if (bits == 32) { memcpy(d, &v, 4); d += 4; }
        else if (bits == 24) { int s = (int)(clampv(v, -1.f, 1.f) * 8388607.f); *d++ = (unsigned char)s; *d++ = (unsigned char)(s >> 8); *d++ = (unsigned char)(s >> 16); }
        else { int s = clampv((int)floorf(v * 32767.f + (r.next() + r.next()) * .5f + .5f), -32768, 32767); *d++ = (unsigned char)s; *d++ = (unsigned char)(s >> 8); }
    }
    o.n += dn; return true;
}
// 曲を実時間より速く音声にする。step() を少しずつ呼ぶ
struct RenderJob {
    Core* c = nullptr; Vec<float> pcm; int sr = 48000; double total = 1; bool active = false; int tail = 0; bool failed = false;
    void begin(const Song& s, float rate, const float* p, int rateHz) {
        end(); c = new Core; c->offline = true; sr = rateHz; memcpy(c->e.p, p, sizeof c->e.p); c->e.prepare((float)sr);
        c->song = new Song(s); c->rate = rate; c->followHost = false; pcm.clear(); total = s.seconds(s.endTick(), rate) * sr; tail = 0; failed = false;
        c->ui.push(mk(C_PLAY)); active = true;
    }
    bool step(int blocks) { // 終わったら true
        float L[512], R[512];
        while (blocks-- > 0) {
            c->process(L, R, 512); int k = pcm.n; pcm.resize(k + 1024); if (pcm.n != k + 1024 || pcm.n > 480000000) { failed = true; return true; }
            for (int i = 0; i < 512; i++) { pcm[k + 2 * i] = L[i]; pcm[k + 2 * i + 1] = R[i]; }
            if (!c->playing) { tail += 512; if (tail > sr / 2 && (loadf(c->e.dispPeak) < 2e-4f || tail > sr * 8)) {
                int f = tmin(pcm.n / 2, sr / 4); for (int i = 0; i < f; i++) { float g = (float)i / f; pcm[pcm.n - 1 - 2 * i] *= g; pcm[pcm.n - 2 - 2 * i] *= g; } return true; } }
        }
        return false;
    }
    float progress() const { return clampv((float)(pcm.n / 2 / tmax(1.0, total + sr * 2.0)), 0.f, 1.f); }
    void end() { if (c) { delete c->song; delete c; c = nullptr; } active = false; }
};
} // namespace st
