// 画面と操作。全プラットフォーム共通。
#pragma once
#include "core.h"
#include "gfx.h"
namespace st {
// 各 OS が用意する機能
struct Plat {
    void* ctx = nullptr; bool plugin = false, android = false;
    void (*openFile)(void*) = nullptr;                                                    // 結果は App::fileOpened へ
    void (*saveFile)(void*, const char* name, const char* mime, const unsigned char*, int) = nullptr; // 結果は App::toast へ
    int (*midiCount)(void*, bool out) = nullptr; void (*midiName)(void*, bool out, int, char*, int) = nullptr; void (*midiSelect)(void*, bool out, int) = nullptr;
    void (*paramEdit)(void*, int id, int phase, float v) = nullptr;                       // 0 開始 1 変更 2 終了
    void (*netConfig)(void*) = nullptr; void (*localIp)(void*, char*, int) = nullptr;
    double (*nowMs)() = nullptr;
    int (*devScan)(void*) = nullptr;                                                      // つながっている Novation 機器 (1 << Dev の和)
    bool (*dragFile)(void*, const char* name, const unsigned char*, int) = nullptr;        // 書き出した MIDI を DAW へ引きずる
};
enum { T_BG = 0xFF10282A, T_PANEL = 0xFF183A3B, T_UP = 0xFF235051, T_INK = 0xFFF4EAD4, T_SUB = 0xFFA3BDB2, T_GOLD = 0xFFF2A71F, T_RED = 0xFFE4573D, T_BRASS = 0xFFDDB662, T_DARK = 0xFF0B1D1F };
enum ZoneT { Z_NONE, Z_KNOB, Z_BTN, Z_PAD, Z_NECK, Z_KEYS, Z_TEMPO, Z_SEEK, Z_POPBG, Z_POPITEM, Z_CHOICE, Z_EGRID, Z_EKEYS, Z_ERULER, Z_EBAR, Z_EVEL };
enum Act { A_TAB, A_PLAY, A_REC, A_PANIC, A_MENU, A_TOGGLE, A_VIEW, A_OCT, A_CHIK, A_TARAF, A_OPEN, A_SMID, A_SWAV, A_NEW, A_UNDO, A_LOOP, A_METRO, A_TRACK, A_RATE, A_BITS, A_NORM, A_LATCH, A_CLOCK, A_OSCIN, A_OSCOUT, A_IPKEY, A_SYNC, A_CANCEL, A_PRESETSTEP, A_TRSCROLL, A_EDIT, A_ETOOL, A_EUNDO, A_EREDO, A_EDEL, A_EZOOM, A_LEARN, A_UNLEARN, A_UNLEARNALL, A_OUTMODE, A_BPMKEY };
enum Menu { M_NONE, M_PARAM, M_PRESET, M_MIN, M_MOUT, M_IP, M_ETRACK, M_ESNAP, M_BPM, M_DEV };
struct Zone { float x, y, w, h; ZoneT t; int a, b; };
struct Ptr { bool on = false; Zone z; float x0, y0, x, y, v0; int note = -1, chan = 0, base = 0; bool moved = false; };

#include "editor_data.inc"
struct App {
    Core* core; Plat pl; Fonts font; Canvas cv, neck; Vec<Col> neckPx;
    Vec<Zone> zones; Ptr ptr[10];
    float W = 1100, H = 560; int tab = 0; bool keysView = false; int oct = 0; bool latch = false; int latchPad = -1;
    Pad* pads; int sel = 0, padLit = -1;
    Song song; char songName[96] = "新しい曲"; float tempo = 100; bool loop = false, metro = false, recOn = false; Vec<RecMsg> recBuf; int trScroll = 0;
    int wavRate = 48000, wavBits = 24; bool wavNorm = true; RenderJob job; int preset = 0;
    int midiIn = 0, midiOut = 0; bool clockIn = false, oscIn = true, oscOut = false; char ip[24] = "127.0.0.1"; int portIn = 9000, portOut = 9001; char lastMsg[64] = "";
    Menu menu = M_NONE; int menuParam = 0; float mx = 0, my = 0, mw = 0; float menuScroll = 0;
    char msg[160] = ""; double msgT = -1e9, now = 0; bool dirty = true; float neckKey = -1; float ph = 0, pull = 0; int pullFret = -1; double lastTap = 0; int lastTapParam = -1; float hx = -1, hy = -1; bool wasPlaying = false; float shownPeak = 0;
    unsigned char keyHeld[256]; float ctl = 0; bool quiet = true; float pHash = 0; char bpmTxt[8] = ""; bool bpmFresh = true; bool learn = false; int learnSel = -1; double midiT = -1e9;

    int devNew = 0; double devT = -1e9, touchT[P_COUNT] = {}; signed char btnWas = -1;
    App(Core* c, const Plat& p) : pads(c->pads), core(c), pl(p) { memset(keyHeld, 0, sizeof keyHeld); font.init(); if (p.plugin) oscIn = false; publish(false); }
    ~App() { clearHist(); job.end(); }
    float P(int i) const { return loadf(core->e.p[i]); }
    void setP(int i, float v) { storef(core->e.p[i], v); if (pl.paramEdit) pl.paramEdit(pl.ctx, i, 1, v); dirty = true; }
    void setPOnce(int i, float v) { if (pl.paramEdit) pl.paramEdit(pl.ctx, i, 0, v); setP(i, v); if (pl.paramEdit) pl.paramEdit(pl.ctx, i, 2, v); }
    void toast(const char* s) { snprintf(msg, sizeof msg, "%s", s); msgT = now; dirty = true; }
    void send(const Cmd& c) { core->ui.push(c); }
    void publish(bool keep) { send(mk(C_SONG, keep, 0, 0, tempo / song.tempo[0].bpm, 0, new Song(song))); core->wantLoop = loop; core->metro = metro; dirty = true; }
    void setTempo(float b) { tempo = clampv(b, 20.f, 400.f); send(mk(C_TEMPO, 0, 0, 0, tempo)); dirty = true; }

    // ---- ファイル ----
    void fileOpened(const unsigned char* d, int n, const char* name) {
        Song s; const char* er = s.load(d, n); if (er) { char b[160]; snprintf(b, sizeof b, "開けませんでした：%s", er); toast(b); return; }
        stopRec(); edit = false; song = s; tempo = song.tempo[0].bpm; const char* q = name; for (const char* p = name; *p; p++) if (*p == '/' || *p == '\\') q = p + 1; snprintf(songName, sizeof songName, "%s", q); char* dot = strrchr(songName, '.'); if (dot) *dot = 0; if (!validUtf8(songName)) snprintf(songName, sizeof songName, "読み込んだ曲");
        trScroll = 0; publish(false); tab = 2; char b[160]; snprintf(b, sizeof b, "「%.90s」を読み込みました", songName); toast(b);
    }
    // Novation 機器をさがす
    void scanDev() { devT = now; if (!pl.devScan) return; int m = pl.devScan(pl.ctx), add = m & ~core->devFound; if (m != core->devFound) dirty = true; __atomic_store_n(&core->devFound, m, __ATOMIC_RELAXED); if (add && !core->devSel) for (int d = 1; d < DV_COUNT; d++) if (add >> d & 1) devNew = d; }
    int devShow() const { if (core->devSel == 1) return 0; if (core->devSel >= 2) return core->devSel - 1; for (int d = 1; d < DV_COUNT; d++) if (core->devFound >> d & 1) return d; return 0; }
    // 機器で動かしたつまみを DAW に伝える (オートメーションの記録用)
    void tellHost() { for (int i = 0; i < P_COUNT; i++) { if (__atomic_exchange_n(&core->touched[i], (unsigned char)0, __ATOMIC_ACQUIRE)) { if (!touchT[i] && pl.paramEdit) pl.paramEdit(pl.ctx, i, 0, P(i)); touchT[i] = now; if (pl.paramEdit) pl.paramEdit(pl.ctx, i, 1, P(i)); dirty = true; } else if (touchT[i] && now - touchT[i] > 400) { touchT[i] = 0; if (pl.paramEdit) pl.paramEdit(pl.ctx, i, 2, P(i)); } } }
    bool empty() const { return song.ev.n == 0; }
    void exportMidi() { if (empty()) { toast("まだ音符がありません。録音するかMIDIを開いてください"); return; } Vec<unsigned char> o; song.save(o, tempo / song.tempo[0].bpm, true, songName); char f[128]; snprintf(f, sizeof f, "%s.mid", songName); pl.saveFile(pl.ctx, f, "audio/midi", o.d, o.n); }
    void dragMidi() { if (empty()) { toast("まだ音符がありません。録音するかMIDIを開いてください"); return; } Vec<unsigned char> o; song.save(o, tempo / song.tempo[0].bpm, true, songName); char f[128]; snprintf(f, sizeof f, "%s.mid", songName); pl.dragFile(pl.ctx, f, o.d, o.n); }
    void exportWav() { if (empty()) { toast("まだ音符がありません。録音するかMIDIを開いてください"); return; } if (song.seconds(song.endTick(), tempo / song.tempo[0].bpm) > 1200) { toast("書き出せるのは20分までです"); return; } float p[P_COUNT]; for (int i = 0; i < P_COUNT; i++) p[i] = P(i); job.begin(song, tempo / song.tempo[0].bpm, p, wavRate); dirty = true; }
    void pullRec() { RecMsg m; while (core->rec.pop(m)) recBuf.push(m); }
    void stopRec() {
        if (!recOn) return; recOn = false; pullRec(); if (!recBuf.n) return;
        char nm[64]; int k = 1; for (int i = 0; i < song.tr.n; i++) if (song.tr[i].rec) k++; snprintf(nm, sizeof nm, "録音 %d", k); if (song.tr.n >= kMaxTracks) { recBuf.clear(); toast("トラックは64本までです"); return; } int t = song.addTrack(nm, true, true);
        bool used[16] = {false}; for (int i = 0; i < recBuf.n; i++) used[recBuf[i].st & 15] = true;
        static const unsigned char rp[5][2] = {{101, 0}, {100, 0}, {6, 12}, {101, 127}, {100, 127}}; // ベンド幅 12 半音を曲に書いておく
        for (int c = 0; c < 16; c++) if (used[c]) for (int i = 0; i < 5; i++) song.ev.push(Ev{0, (unsigned char)(0xB0 | c), rp[i][0], rp[i][1], (unsigned char)t});
        bool on[16][128]; memset(on, 0, sizeof on); int last = 0;
        for (int i = 0; i < recBuf.n; i++) { RecMsg m = recBuf[i]; int h = m.st & 0xF0, c = m.st & 15; if (h == 0x90 && m.d2) on[c][m.d1] = true; if (h == 0x80 || (h == 0x90 && !m.d2)) { if (!on[c][m.d1]) continue; on[c][m.d1] = false; } last = tmax(last, m.tick); song.ev.push(Ev{m.tick, m.st, m.d1, m.d2, (unsigned char)t}); }
        for (int c = 0; c < 16; c++) for (int i = 0; i < 128; i++) if (on[c][i]) song.ev.push(Ev{last + 240, (unsigned char)(0x80 | c), (unsigned char)i, 0, (unsigned char)t});
        recBuf.clear(); song.sort(); if (!song.tr[t].notes) { song.removeTrack(t); song.sort(); return; } publish(true); if (edit) { clearHist(); loadEdit(); } }

#include "editor.inc"
    // ---- 状態の保存 ----
    void saveState(Vec<unsigned char>& o) {
        o.clear(); o.append((const unsigned char*)"SITAR01\0", 8); char b[256]; auto put = [&](const char* s) { o.append((const unsigned char*)s, (int)strlen(s)); };
        for (int i = 0; i < P_COUNT; i++) { snprintf(b, sizeof b, "%s=%.5f\n", kParams[i].key, (double)P(i)); put(b); }
        for (int i = 0; i < 8; i++) { snprintf(b, sizeof b, "pad%d=%d\n", i, pads[i].root * 100 + pads[i].type); put(b); }
        const char* k[] = {"ui_tempo", "ui_loop", "ui_metro", "ui_keys", "ui_oct", "ui_preset", "ui_rate", "ui_bits", "ui_norm", "ui_oscin", "ui_oscout", "ui_clock", "ui_sync", "ui_latch"};
        float v[] = {tempo, (float)loop, (float)metro, (float)keysView, (float)oct, (float)preset, (float)wavRate, (float)wavBits, (float)wavNorm, (float)oscIn, (float)oscOut, (float)clockIn, (float)core->followHost, (float)latch};
        for (int i = 0; i < 14; i++) { snprintf(b, sizeof b, "%s=%.4f\n", k[i], (double)v[i]); put(b); }
        snprintf(b, sizeof b, "ip:%s\nname:%s\nui_out=%d\nui_dev=%d\n", ip, songName, core->outMode, core->devSel); put(b);
        for (int i = 0; i < 128; i++) if (core->ccMap[i] >= 0) { snprintf(b, sizeof b, "ccmap%d=%s\n", i, kParams[(int)core->ccMap[i]].key); put(b); }
        if (song.ev.n) { Vec<unsigned char> m; song.save(m, 1, false, songName); put("offtracks="); for (int i = 0; i < song.tr.n; i++) put(song.tr[i].on ? "0" : "1"); snprintf(b, sizeof b, "\nsong=%d\n", m.n); put(b); o.append(m.d, m.n); } }
    bool loadState(const unsigned char* d, int n) {
        if (n < 8 || memcmp(d, "SITAR01", 7)) return false; edit = false; memset(core->ccMap, -1, sizeof core->ccMap); int i = 8; char off[80] = ""; Song s; bool has = false; float tp = tempo;
        while (i < n) { char ln[256]; int k = 0; while (i < n && d[i] != '\n') { if (k < 255) ln[k++] = (char)d[i]; i++; } i++; ln[k] = 0;
            if (!strncmp(ln, "ip:", 3)) { snprintf(ip, sizeof ip, "%.20s", ln + 3); continue; } if (!strncmp(ln, "name:", 5)) { snprintf(songName, sizeof songName, "%.90s", ln + 5); continue; }
            char* e = strchr(ln, '='); if (!e) continue; *e++ = 0; if (!strcmp(ln, "offtracks")) { snprintf(off, sizeof off, "%.70s", e); continue; } if (!strncmp(ln, "ccmap", 5)) { int c = (int)atof(ln + 5); if (c >= 0 && c < 128 && Core::ccOk(c)) for (int p = 0; p < P_COUNT; p++) if (!strcmp(e, kParams[p].key)) core->ccMap[c] = (signed char)p; continue; } float v = (float)atof(e);
            if (!strcmp(ln, "song")) { int m = (int)v; if (m > 0 && m <= n - i && !s.load(d + i, m)) has = true; break; }
            if (!strncmp(ln, "pad", 3) && ln[3] >= '0' && ln[3] < '8') { int q = clampv((int)v, 0, 1111); pads[ln[3] - '0'] = Pad{(unsigned char)(q / 100), (unsigned char)clampv(q % 100, 0, CH_TYPES - 1)}; continue; }
            if (!strncmp(ln, "ui_", 3)) { const char* q = ln + 3; if (!strcmp(q, "tempo")) tp = clampv(v, 20.f, 400.f); else if (!strcmp(q, "loop")) loop = v > .5f; else if (!strcmp(q, "metro")) metro = v > .5f; else if (!strcmp(q, "keys")) keysView = v > .5f; else if (!strcmp(q, "oct")) oct = clampv((int)v, -2, 2); else if (!strcmp(q, "preset")) preset = clampv((int)v, 0, kPresetCount - 1); else if (!strcmp(q, "rate")) wavRate = v > 9e4f ? 96000 : v > 47e3f ? 48000 : 44100; else if (!strcmp(q, "bits")) wavBits = v > 30 ? 32 : v > 20 ? 24 : 16; else if (!strcmp(q, "norm")) wavNorm = v > .5f; else if (!strcmp(q, "oscin")) oscIn = v > .5f; else if (!strcmp(q, "oscout")) oscOut = v > .5f; else if (!strcmp(q, "clock")) clockIn = v > .5f; else if (!strcmp(q, "sync")) core->followHost = v > .5f; else if (!strcmp(q, "latch")) latch = v > .5f; else if (!strcmp(q, "dev")) core->devSel = clampv((int)v, 0, (int)DV_COUNT); else if (!strcmp(q, "out")) core->outMode = (unsigned char)clampv((int)v, 0, 2); continue; }
            for (int p = 0; p < P_COUNT; p++) if (!strcmp(ln, kParams[p].key)) storef(core->e.p[p], clampv(v, kParams[p].lo, kParams[p].hi)); }
        song.reset(100); if (has) { song = s; for (int t = 0; t < song.tr.n && off[t]; t++) song.tr[t].on = off[t] != '1'; for (int t = 0; t < song.tr.n; t++) song.tr[t].rec = !strncmp(song.tr[t].name, "録音 ", 7); }
        tempo = tp; core->followClock = clockIn; publish(false); return true; }

    // ---- 一定間隔で呼ぶ。再描画が要るなら true ----
    bool tick() {
        double t = pl.nowMs ? pl.nowMs() : now + 33; float dt = (float)clampv(t - now, 1.0, 100.0); now = t; void* g; while (core->trash.pop(g)) delete (Song*)g;
        pullRec(); bool playing = core->dispPlay; if (recOn && wasPlaying && !playing) stopRec(); if (playing != wasPlaying) dirty = true; wasPlaying = playing;
        if (clockIn || (pl.plugin && core->followHost)) { float b = loadf(core->dispBpm); if (fabsf(b - tempo) > .05f && b > 19) { tempo = b; dirty = true; } }
        if (now - devT > 2000) scanDev(); if (devNew && now - msgT > 1500) { char b[128]; snprintf(b, sizeof b, "%s を見つけました。つまみを自動で割り当てました", kDevNames[devNew]); devNew = 0; toast(b); } tellHost();
        if (core->btnPad != btnWas) { btnWas = core->btnPad; padLit = btnWas; if (btnWas >= 0) sel = btnWas; dirty = true; }
        if (learn && learnSel >= 0) { int c = __atomic_exchange_n(&core->lastCC, -1, __ATOMIC_RELAXED); if (c >= 0) { for (int i = 0; i < 128; i++) if (core->ccMap[i] == learnSel) core->ccMap[i] = -1; core->ccMap[c] = (signed char)learnSel; char b[96]; snprintf(b, sizeof b, "「%s」を CC %d に割り当てました", kParams[learnSel].name, c); toast(b); } }
        if (now - midiT < 400) dirty = true;
        if (job.active) { double t0 = t; bool done = false; do { done = job.step(8); } while (!done && pl.nowMs && pl.nowMs() - t0 < 26); dirty = true;
            if (done) { Vec<unsigned char> o; bool ok = !job.failed && makeWav(job.pcm, wavRate, wavBits, wavNorm, o); job.end(); Vec<float> z; job.pcm.swap(z); if (ok) { char f[128]; snprintf(f, sizeof f, "%s.wav", songName); pl.saveFile(pl.ctx, f, "audio/x-wav", o.d, o.n); } else toast("メモリーが足りず書き出せませんでした"); } }
        shownPeak = loadf(core->e.dispPeak); ph += dt * .021f; bool snd = shownPeak > .0012f; float hs = 0; for (int i = 0; i < P_COUNT; i++) hs = hs * 1.7f + P(i); if (hs != pHash) { pHash = hs; dirty = true; } bool r = dirty || snd || !quiet || playing || now - msgT < 3400; quiet = !snd; dirty = false; return r; }

    // ---- 部品 ----
    void zone(float x, float y, float w, float h, ZoneT t, int a = 0, int b = 0) { zones.push(Zone{x, y, w, h, t, a, b}); }
    bool hot(float x, float y, float w, float h) const { return !pl.android && hx >= x && hx < x + w && hy >= y && hy < y + h && menu == M_NONE; }
    bool pressed(ZoneT t, int a, int b) const { for (int i = 0; i < 10; i++) if (ptr[i].on && ptr[i].z.t == t && ptr[i].z.a == a && ptr[i].z.b == b) return true; return false; }
    void txt(const char* s, float x, float y, float sz, Col c, int al = 0, float maxw = 0, int f = 0) { font.draw(cv, s, x, y, sz, c, al, f, maxw); }
    void btn(float x, float y, float w, float h, const char* s, int act, int arg = 0, bool on = false, Col onc = T_GOLD, float sz = 14) {
        bool pr = pressed(Z_BTN, act, arg); Col bg = on ? onc : pr ? mixc(T_UP, T_INK, .18f) : hot(x, y, w, h) ? mixc(T_UP, T_INK, .08f) : T_UP;
        cv.rrect(x, y, w, h, 7, solid(bg)); txt(s, x + w / 2, y + h / 2, sz, on ? T_DARK : T_INK, 1, w - 10); zone(x, y, w, h, Z_BTN, act, arg); }
    void pair(float x, float y, float w, float h, const char* a, const char* b, bool second, int act, int arg) { cv.rrect(x, y, w, h, 7, solid(T_PANEL)); cv.rrect(x + (second ? w / 2 : 0) + 2, y + 2, w / 2 - 4, h - 4, 5, solid(T_BRASS)); txt(a, x + w * .25f, y + h / 2, 13.5f, second ? (Col)T_INK : (Col)T_DARK, 1); txt(b, x + w * .75f, y + h / 2, 13.5f, second ? (Col)T_DARK : (Col)T_INK, 1); zone(x, y, w, h, Z_BTN, act, arg); }
    void drop(float x, float y, float w, float h, const char* s, int m, int arg) { cv.rrect(x, y, w, h, 7, solid(hot(x, y, w, h) ? mixc(T_DARK, T_INK, .06f) : (Col)T_DARK)); txt(s, x + 12, y + h / 2, 14, T_INK, 0, w - 38); float cx = x + w - 16, cy = y + h / 2; cv.tri(cx - 5, cy - 3, cx + 5, cy - 3, cx, cy + 4, T_BRASS); zone(x, y, w, h, Z_BTN, A_MENU, m * 100 + arg); }
    void choice(float x, float y, float w, float h, int param, float sz = 13) { const ParamDef& d = kParams[param]; int n = d.steps + 1, cur = (int)(P(param) + .5f); float cw = w / n; cv.rrect(x, y, w, h, 7, solid(T_DARK)); for (int i = 0; i < n; i++) { if (i == cur) cv.rrect(x + i * cw + 2, y + 2, cw - 4, h - 4, 5, solid(T_GOLD)); txt(d.labels[i], x + i * cw + cw / 2, y + h / 2, sz, i == cur ? (Col)T_DARK : (Col)T_INK, 1, cw - 4); zone(x + i * cw, y, cw, h, Z_CHOICE, param, i); } }
    int ccOf(int id) const { for (int i = 0; i < 128; i++) if (core->ccMap[i] == id) return i; return -1; }
    // つまみは糸巻き(クンティ)を正面から見た形
    void knob(float cx, float cy, float r, int id) {
        const ParamDef& d = kParams[id]; float n = paramNorm(id, P(id)), a0 = kPi * .75f, sw = kPi * 1.5f, a = a0 + sw * n; bool act = pressed(Z_KNOB, id, 0) || hot(cx - r - 10, cy - r - 6, 2 * r + 20, 2 * r + 34);
        cv.arc(cx, cy, r + 5, 3, a0, a0 + sw, T_DARK); cv.arc(cx, cy, r + 5, 3, a0, a, T_GOLD);
        cv.reset(); cv.subs.push(0); for (int i = 0; i < 72; i++) { float t = 2 * kPi * i / 72, q = r * (.93f + .055f * cosf(9 * (t - a))); cv.line(cx + q * cosf(t), cy + q * sinf(t)); }
        cv.fill(lin(act ? 0xFF9A5234 : 0xFF834128, 0xFF3E190F, cx - r * .5f, cy - r, cx + r * .4f, cy + r)); cv.circle(cx, cy, r * .56f, lin(0xFF5B2A1A, 0xFF7E4029, cx, cy - r, cx, cy + r));
        cv.seg(cx + cosf(a) * r * .38f, cy + sinf(a) * r * .38f, cx + cosf(a) * r * .86f, cy + sinf(a) * r * .86f, 3, T_INK);
        char b[32]; paramText(id, P(id), b, sizeof b); txt(act && !learn ? b : d.name, cx, cy + r + 17, 13, act ? (Col)T_GOLD : (Col)T_INK, 1);
        int cc_ = ccOf(id); bool au = cc_ < 0; if (au) { int mk_ = core->devMask(-1); for (int dv = DV_COUNT - 1; dv > 0 && cc_ < 0; dv--) if (mk_ >> dv & 1) cc_ = devCcOf(dv, id, devPair(mk_)); if (cc_ >= 0 && core->ccMap[cc_] >= 0) cc_ = -1; } if (learn && learnSel == id) cv.arc(cx, cy, r + 9, 2.5f, 0, 2 * kPi, T_INK); if (learn && cc_ >= 0) { snprintf(b, sizeof b, "CC%d", cc_); cv.rrect(cx - 24, cy - 11, 48, 22, 6, solid(au ? (Col)T_SUB : (Col)T_GOLD)); txt(b, cx, cy, 13, T_DARK, 1); } zone(cx - r - 14, cy - r - 8, 2 * r + 28, 2 * r + 36, Z_KNOB, id, 0); }

    // ---- 画面全体 ----
    void draw(Col* px, int w, int h, int stride) {
        float s = tmin(h / 440.f, w / 940.f); if (!pl.android) s = tmin(s, tmax(w / 1100.f, 1.f)); s = tmax(s, .5f); W = w / s; H = h / s; ctl = s;
        cv.begin(px, w, h, stride, s); zones.clear();
        for (int y = 0; y < h; y++) { Col* d = px + y * stride; for (int x = 0; x < w; x++) d[x] = T_BG; }
        float nh = clampv(H * .37f, 158.f, 230.f), top = 50; header(top);
        float cy = top + 6, ch = H - nh - top - 14;
        if (edit) { drawEdit(top); } else {
        if (tab == 0) tone(14, cy, W - 28, ch); else if (tab == 1) chord(14, cy, W - 28, ch); else if (tab == 2) songTab(14, cy, W - 28, ch); else link(14, cy, W - 28, ch);
        play(H - nh, nh); }
        if (menu != M_NONE) drawMenu(); if (job.active) progress();
        double age = now - msgT; if (age < 3200) { float a = age > 2800 ? (float)(3200 - age) / 400.f : 1.f; float tw = tmin(font.width(msg, 14, s) + 40, W - 60); cv.rrect((W - tw) / 2, 60, tw, 38, 9, solid(rgba(T_INK, a))); txt(msg, W / 2, 79, 14, rgba(T_DARK, a), 1, tw - 24); } }
    void header(float h) {
        cv.rect(0, 0, W, h, solid(T_DARK)); font.draw(cv, "\xEE\x80\x80", 20, h / 2 - 4, 47, T_BRASS, 0, 1); // ロゴ s;tar (tools/logo.py)
        const char* t[4] = {"音色", "コード", "曲", "連携"}; float x = 142; for (int i = 0; i < 4; i++) { float w = i == 1 ? 76.f : 62.f; bool on = tab == i; txt(t[i], x + w / 2, h / 2, 15.5f, on ? (Col)T_INK : (Col)T_SUB, 1); if (on) cv.rect(x + 12, h - 4, w - 24, 4, solid(T_GOLD)); zone(x, 0, w, h, Z_BTN, A_TAB, i); x += w; }
        if (tab == 0 && !edit) { btn(x + 8, 9, 96, h - 18, "MIDIラーン", A_LEARN, 0, learn, T_GOLD, 13); x += 104; }
        float r = W - 14; r -= 58; btn(r, 9, 58, h - 18, "消音", A_PANIC, 0, false, T_GOLD, 13);
        r -= 96; cv.rrect(r, 9, 88, h - 18, 7, solid(T_BG)); char b[32]; snprintf(b, sizeof b, "%.1f", (double)tempo); txt("♩=", r + 9, h / 2, 13, T_SUB); txt(b, r + 80, h / 2, 16, T_INK, 2); zone(r, 0, 88, h, Z_TEMPO);
        bool pl_ = core->dispPlay; r -= 50; float bx = r, by = 9, bs = h - 18; cv.rrect(bx, by, 42, bs, 7, solid(pl_ ? (Col)T_GOLD : (Col)T_UP)); float cx = bx + 21, cy = h / 2; if (pl_) cv.rect(cx - 6, cy - 6, 12, 12, solid(T_DARK)); else cv.tri(cx - 5, cy - 8, cx - 5, cy + 8, cx + 9, cy, T_INK); zone(bx, 0, 42, h, Z_BTN, A_PLAY);
        r -= 50; cv.rrect(r, by, 42, bs, 7, solid(recOn ? (Col)T_RED : (Col)T_UP)); cv.circle(r + 21, cy, 7, solid(recOn ? (Col)T_INK : (Col)T_RED)); zone(r, 0, 42, h, Z_BTN, A_REC);
        float mxw = 70, m = clampv(20 * log10f(shownPeak + 1e-5f) / 48 + 1, 0.f, 1.f); r -= mxw + 12; if (r > x + 8) { cv.rrect(r, cy - 3, mxw, 6, 3, solid(T_UP)); if (m > .02f) cv.rrect(r, cy - 3, tmax(6.f, mxw * m), 6, 3, solid(m > .97f ? (Col)T_RED : (Col)T_BRASS)); } }
    void tone(float x, float y, float w, float h) {
        cv.rrect(x, y, w, h, 10, solid(T_PANEL)); float ry = y + 10; 
        if (learn) { char b[128]; int c = learnSel >= 0 ? ccOf(learnSel) : -1; if (learnSel < 0) snprintf(b, sizeof b, devShow() ? "割り当てたいつまみを選んでください（灰色は %s%s の自動割り当て）" : "割り当てたいつまみを選んでください", kDevNames[devShow()], core->devMask(-1) & ~(1 << devShow()) ? " など" : ""); else if (c < 0) snprintf(b, sizeof b, "「%s」：MIDI機器のつまみを動かしてください", kParams[learnSel].name); else snprintf(b, sizeof b, "「%s」＝ CC %d　機器を動かすと割り当て直します", kParams[learnSel].name, c);
            txt(b, x + 16, ry + 17, 14.5f, T_GOLD, 0, w - 330); if (c >= 0) btn(x + w - 300, ry, 76, 34, "解除", A_UNLEARN); btn(x + w - 216, ry, 104, 34, "すべて解除", A_UNLEARNALL); btn(x + w - 104, ry, 92, 34, "完了", A_LEARN, 0, true); }
        else { txt("音色", x + 16, ry + 17, 14, T_SUB); drop(x + 56, ry, 232, 34, kPresets[preset].name, M_PRESET, 0); btn(x + 294, ry, 34, 34, "‹", A_PRESETSTEP, 0); btn(x + 332, ry, 34, 34, "›", A_PRESETSTEP, 1);
        float dx = x + 392; txt("サ", dx, ry + 17, 14, T_SUB); drop(dx + 22, ry, 66, 34, kNoteNames[(int)P(P_ROOT)], M_PARAM, P_ROOT); txt("共鳴弦", dx + 106, ry + 17, 14, T_SUB); drop(dx + 156, ry, 150, 34, kRagaNames[(int)P(P_RAGA)], M_PARAM, P_RAGA); choice(x + w - 162, ry, 150, 34, P_JUST); }
        static const int row[2][9] = {{P_JAWARI, P_PLUCKPOS, P_HARDNESS, P_NOISE, P_DECAY, P_RELEASE, P_BODY, P_REVERB, P_VOLUME}, {P_TARAF, P_TARAF_DECAY, P_CHIKARI, P_WIDTH, P_VIBRATO, P_GLIDE, P_BEND, P_TUNE, -1}};
        float ky = ry + 44, kh = (h - 54) / 2, r = clampv(kh * .5f - 19, 15.f, 34.f); for (int j = 0; j < 2; j++) for (int i = 0; i < 9; i++) if (row[j][i] >= 0) { float cw = (w - 20) / (j ? 8 : 9); knob(x + 10 + cw * (i + .5f), ky + kh * j + r + 5, r, row[j][i]); } }
    void chordName(const Pad& p, char* b, int n) { snprintf(b, (size_t)n, "%s%s", kNoteNames[p.root], kChordSuffix[p.type]); }
    void chord(float x, float y, float w, float h) {
        float lw = w * .43f, gp = 8, pw = (lw - gp * 3) / 4, ph_ = (h - gp) / 2; char b[32];
        for (int i = 0; i < 8; i++) { float X = x + (i % 4) * (pw + gp), Y = y + (i / 4) * (ph_ + gp); bool on = padLit == i; cv.rrect(X, Y, pw, ph_, 10, on ? solid(T_GOLD) : lin(0xFF6B3322, 0xFF44190F, X, Y, X, Y + ph_)); if (i == sel) cv.frame(X, Y, pw, ph_, 10, 2.5f, T_BRASS); chordName(pads[i], b, sizeof b); txt(b, X + pw / 2, Y + ph_ / 2, strlen(b) > 5 ? 19.f : 24.f, on ? (Col)T_DARK : (Col)T_INK, 1, pw - 8); zone(X, Y, pw, ph_, Z_PAD, i); }
        float rx = x + lw + 14, rw = w - lw - 14, rh = (h - 6 * 4) / 5; cv.rrect(rx, y, rw, h, 10, solid(T_PANEL)); rx += 12; rw -= 24; float ry = y + 5; const Pad& p = pads[sel];
        rh = (h - 10 - 4 * 5) / 5; float cw = rw / 12; for (int i = 0; i < 12; i++) chip(rx + i * cw, ry, cw - 3, rh, kNoteNames[i], p.root == i, 0, i); ry += rh + 5;
        float tw = rw / 6; for (int i = 0; i < 12; i++) chip(rx + (i % 6) * tw, ry + (i / 6) * (rh + 5), tw - 3, rh, kChordTypes[i], p.type == i, 1, i); ry += 2 * (rh + 5);
        float bw = rw * .66f; choice(rx, ry, bw, rh, P_PATTERN, 12.5f); btn(rx + bw + 8, ry, rw - bw - 8, rh, "鳴らし続ける", A_LATCH, 0, latch, T_GOLD, 13); ry += rh + 5;
        choice(rx, ry, rw * .42f, rh, P_STRUMDIR, 12.5f); float sx = rx + rw * .42f + 8, sw = rw * .24f - 8; slider(sx, ry, sw, rh, P_STRUMTIME); bool one = P(P_CHORDMODE) > .5f; if (one) snprintf(b, sizeof b, "1本指：%s", kChordTypes[clampv((int)(P(P_CHORDTYPE) + .5f), 0, CH_TYPES - 1)]); btn(rx + bw + 8, ry, rw - bw - 8, rh, one ? b : "1本指コード", A_TOGGLE, P_CHORDMODE, P(P_CHORDMODE) > .5f, T_GOLD, 13); }
    void slider(float x, float y, float w, float h, int id) { char b[32], c[64]; paramText(id, P(id), b, sizeof b); snprintf(c, sizeof c, "幅 %s", b); cv.rrect(x, y, w, h, 7, solid(T_DARK)); float n = paramNorm(id, P(id)); if (n > .02f) cv.rrect(x, y, tmax(14.f, w * n), h, 7, solid(T_UP)); txt(c, x + w / 2, y + h / 2, 12.5f, T_INK, 1, w - 6); zone(x, y, w, h, Z_KNOB, id, 1); }
    void chip(float x, float y, float w, float h, const char* s, bool on, int kind, int v) { cv.rrect(x, y, w, h, 6, solid(on ? (Col)T_BRASS : hot(x, y, w, h) ? mixc(T_UP, T_INK, .08f) : (Col)T_UP)); txt(s, x + w / 2, y + h / 2, 13, on ? (Col)T_DARK : (Col)T_INK, 1, w - 4); zone(x, y, w, h, Z_CHOICE, 1000 + kind, v); }
    void songTab(float x, float y, float w, float h) {
        float bw = 176, bh = tmin(38.f, (h - 4 * 6) / 5), g = tmin(8.f, (h - bh * 5) / 4); const char* s[5] = {"MIDIを開く", pl.dragFile ? "MIDIを書き出す／ドラッグ" : "MIDIを書き出す", "音声を書き出す", "録音を1つ取り消す", "新しい曲"}; int a[5] = {A_OPEN, A_SMID, A_SWAV, A_UNDO, A_NEW};
        for (int i = 0; i < 5; i++) btn(x, y + i * (bh + g), bw, bh, s[i], a[i], 0, i == 2, T_GOLD, i == 1 && pl.dragFile ? 12.5f : 14.f);
        float px = x + bw + 12, pw = w - bw - 12; cv.rrect(px, y, pw, h, 10, solid(T_PANEL)); px += 14; pw -= 28; float yy = y + 8;
        txt(songName, px, yy + 12, 16, T_INK, 0, pw - 420); double sec = song.seconds(song.endTick(), tempo / song.tempo[0].bpm), ps = song.seconds((int)loadf(core->dispPos), tempo / song.tempo[0].bpm); char b[64]; snprintf(b, sizeof b, "%d:%02d / %d:%02d", (int)ps / 60, (int)ps % 60, (int)sec / 60, (int)sec % 60); txt(b, px + pw - 294, yy + 12, 14, T_SUB, 2); btn(px + pw - 284, yy - 2, 82, 28, "音符を編集", A_EDIT, 0, true, T_GOLD, 13);
        btn(px + pw - 196, yy - 2, 82, 28, "繰り返し", A_LOOP, 0, loop, T_BRASS, 13); btn(px + pw - 108, yy - 2, 108, 28, "メトロノーム", A_METRO, 0, metro, T_BRASS, 13); yy += 32;
        float oh = 30, rh = tmax(46.f, (h - 32 - 8 - oh - 12) * .46f); roll(px, yy, pw, rh); yy += rh + 6;
        float lh = y + h - oh - 8 - yy, row = 28; int vis = tmax(1, (int)(lh / row)); trScroll = clampv(trScroll, 0, tmax(0, song.tr.n - vis)); float cw = pw / 2; (void)cw;
        if (!song.tr.n) txt("赤いボタンで録音するか、MIDIを開くとここに並びます", px, yy + lh / 2, 13.5f, T_SUB, 0, pw);
        for (int i = 0; i < vis && i + trScroll < song.tr.n; i++) { int t = i + trScroll; float Y = yy + i * row; const Track& k = song.tr[t]; cv.rrect(px, Y + 3, 34, 20, 10, solid(k.on ? (Col)T_GOLD : (Col)T_DARK)); cv.circle(px + (k.on ? 24 : 10), Y + 13, 7, solid(k.on ? (Col)T_DARK : (Col)T_SUB)); txt(k.name, px + 46, Y + 13, 14, k.on ? (Col)T_INK : (Col)T_SUB, 0, pw - 180); snprintf(b, sizeof b, "%d音", k.notes); txt(b, px + pw - (song.tr.n > vis ? 48 : 4), Y + 13, 13, T_SUB, 2); zone(px, Y, pw - 106, row, Z_BTN, A_TRACK, t); btn(px + pw - (song.tr.n > vis ? 150 : 106), Y + 2, 48, 22, "編集", A_EDIT, t + 1, false, T_GOLD, 12); }
        if (song.tr.n > vis) { btn(px + pw - 38, yy, 38, tmax(18.f, lh / 2 - 2), "▲", A_TRSCROLL, 0, false, T_GOLD, 11); btn(px + pw - 38, yy + lh / 2 + 2, 38, tmax(18.f, lh / 2 - 2), "▼", A_TRSCROLL, 1, false, T_GOLD, 11); }
        yy = y + h - oh - 8; txt("音声 WAV", px, yy + oh / 2, 13, T_SUB); float ox = px + 72; const int sr[3] = {44100, 48000, 96000}, bt[3] = {16, 24, 32}; const char* sn[3] = {"44.1kHz", "48kHz", "96kHz"}; const char* bn[3] = {"16bit", "24bit", "32bit"}; for (int i = 0; i < 3; i++) { btn(ox, yy, 66, oh, sn[i], A_RATE, sr[i], wavRate == sr[i], T_BRASS, 12.5f); ox += 70; } ox += 8; for (int i = 0; i < 3; i++) { btn(ox, yy, 54, oh, bn[i], A_BITS, bt[i], wavBits == bt[i], T_BRASS, 12.5f); ox += 58; } ox += 8; btn(ox, yy, tmin(120.f, px + pw - ox), oh, "音量をそろえる", A_NORM, 0, wavNorm, T_BRASS, 12.5f); }
    void roll(float x, float y, float w, float h) {
        cv.rrect(x, y, w, h, 7, solid(T_DARK)); zone(x, y, w, h, Z_SEEK); int end = tmax(song.endTick(), PPQ * 16), lo = 127, hi = 0; for (int i = 0; i < song.ev.n; i++) if ((song.ev[i].st & 0xF0) == 0x90 && song.ev[i].d1 > 27) { lo = tmin(lo, (int)song.ev[i].d1); hi = tmax(hi, (int)song.ev[i].d1); } if (hi < lo) { lo = 48; hi = 72; } lo -= 2; hi += 2;
        float bars = (float)end / (PPQ * 4); int st_ = bars > 160 ? 32 : bars > 64 ? 16 : bars > 24 ? 4 : 1; for (int i = st_; i < bars; i += st_) cv.rect(x + w * i / bars, y, 1, h, solid(T_UP));
        cv.clip(x, y, w, h); int stp = song.ev.n / 6000 + 1, c = 0; for (int i = 0; i < song.ev.n; i++) { const Ev& e = song.ev[i]; if ((e.st & 0xF0) != 0x90 || !e.d2 || (c++ % stp)) continue; int j = i + 1, lim = tmin(song.ev.n, i + 200); while (j < lim && !(song.ev[j].d1 == e.d1 && song.ev[j].tr == e.tr && ((song.ev[j].st & 0xF0) == 0x80 || ((song.ev[j].st & 0xF0) == 0x90)))) j++; float X = x + w * e.tick / end, X2 = x + w * (j < lim ? song.ev[j].tick : e.tick + 240) / end, Y = y + h - (e.d1 - lo + 1.f) * h / (hi - lo + 1); bool on = song.tr[e.tr].on; cv.rect(X, Y, tmax(2.f, X2 - X - .5f), tmax(2.f, h / (hi - lo + 1)), solid(rgba(on ? (Col)T_BRASS : (Col)T_SUB, on ? .55f + .45f * e.d2 / 127.f : .25f))); }
        if (recOn) for (int i = 0; i < recBuf.n; i++) if ((recBuf[i].st & 0xF0) == 0x90) { float X = x + w * recBuf[i].tick / end, Y = y + h - (recBuf[i].d1 - lo + 1.f) * h / (hi - lo + 1); cv.rect(X, Y, 3, 3, solid(T_RED)); }
        float X = x + w * clampv(loadf(core->dispPos) / end, 0.f, 1.f); cv.rect(X - 1, y, 2, h, solid(recOn ? (Col)T_RED : (Col)T_INK)); cv.noClip(); }
    void link(float x, float y, float w, float h) {
        cv.rrect(x, y, w, h, 10, solid(T_PANEL)); x += 16; w -= 32; char b[128]; float row = tmin(44.f, (h - 14) / 6), y0 = y + 7, bh = tmin(34.f, row - 6);
        auto nova = [&](float Y, float lx, float dw_) { char s[160]; devText(core->devSel, s, sizeof s); txt("Novation", x, Y + row / 2, 14.5f, T_INK); drop(x + lx, Y + (row - bh) / 2, dw_, bh, s, M_DEV, 0); int d = devShow(); txt(core->devSel == 1 ? "自動割り当ては使いません" : d ? "つまみとボタンを割り当て済み。番号は「MIDIラーン」で見られます" : "Launchkey と Launch Control をつなぐと自動で割り当てます", x + lx + dw_ + 14, Y + row / 2, 13.5f, d ? (Col)T_GOLD : (Col)T_SUB, 0, w - lx - dw_ - 14); };
        if (pl.plugin) {
            txt("曲の再生をDAWに合わせる", x, y0 + row * .5f, 14.5f, T_INK); btn(x + 260, y0 + (row - bh) / 2, 90, bh, core->followHost ? "オン" : "オフ", A_SYNC, 0, core->followHost);
            float y1 = y0 + row; txt("DAWへ送るMIDI", x, y1 + row * .5f, 14.5f, T_INK); const char* om[3] = {"送らない", "コードだけ", "演奏と曲もすべて"}; float ox = x + 260; for (int i = 0; i < 3; i++) { float bw = i == 2 ? 140.f : 100.f; btn(ox, y1 + (row - bh) / 2, bw, bh, om[i], A_OUTMODE, i, core->outMode == i, T_GOLD, 13); ox += bw + 8; } y0 += row; nova(y0 + row, 260, 300); y0 += row;
            const char* l[4] = {"ノート C1（24）：チカーリー弦をかき鳴らす　　ノート D1（26）：共鳴弦をなでる", "モジュレーション（CC1）：揺れ　　サステイン（CC64）：弦を伸ばす", "ピッチベンド：ミーンド。幅は「音色」タブの「ベンド幅」で設定", ""};
            for (int i = 0; i < 3; i++) txt(l[i], x, y0 + row * (i + 1.5f), 13.5f, T_SUB, 0, w); return; }
        float c2 = x + w * .5f + 10, lw = 104, dw = w * .5f - lw - 14;
        auto dev = [&](bool out, int sel_, char* o) { if (sel_ == 0) snprintf(o, 128, "%s", out ? "使わない" : "すべて受ける"); else { o[0] = 0; if (pl.midiName && sel_ - 1 < pl.midiCount(pl.ctx, out)) pl.midiName(pl.ctx, out, sel_ - 1, o, 128); if (!o[0]) snprintf(o, 128, "使わない"); } };
        float Y = y0; dev(false, midiIn, b); txt("MIDI入力", x, Y + row / 2, 14.5f, T_INK); drop(x + lw, Y + (row - bh) / 2, dw, bh, b, M_MIN, 0); dev(true, midiOut, b); txt("MIDI出力", c2, Y + row / 2, 14.5f, T_INK); drop(c2 + lw, Y + (row - bh) / 2, dw, bh, b, M_MOUT, 0);
        Y += row; nova(Y, lw, dw); Y += row; txt("テンポ同期", x, Y + row / 2, 14.5f, T_INK); btn(x + lw, Y + (row - bh) / 2, tmin(dw, 230.f), bh, "MIDIクロックに合わせる", A_CLOCK, 0, clockIn, T_GOLD, 13);
        txt("OSC受信", c2, Y + row / 2, 14.5f, T_INK); snprintf(b, sizeof b, "ポート %d", portIn); btn(c2 + lw, Y + (row - bh) / 2, 118, bh, b, A_OSCIN, 0, oscIn, T_GOLD, 13);
        Y += row; txt("OSC送信", c2, Y + row / 2, 14.5f, T_INK); snprintf(b, sizeof b, "ポート %d", portOut); btn(c2 + lw, Y + (row - bh) / 2, 118, bh, b, A_OSCOUT, 0, oscOut, T_GOLD, 13); snprintf(b, sizeof b, "%s", ip); drop(c2 + lw + 126, Y + (row - bh) / 2, tmax(140.f, dw - 126), bh, b, M_IP, 0);
        char me[64] = ""; if (pl.localIp) pl.localIp(pl.ctx, me, sizeof me); txt("この端末", x, Y + row / 2, 14.5f, T_INK); txt(me[0] ? me : "ネットワークに未接続", x + lw, Y + row / 2, 14.5f, T_BRASS, 0, dw);
        Y += row; snprintf(b, sizeof b, "最後に受けた信号：%s", lastMsg[0] ? lastMsg : "なし"); txt(b, x + 18, Y + row / 2, 13.5f, T_SUB, 0, w); cv.circle(x + 6, Y + row / 2, 5, solid(now - midiT < 250 ? (Col)T_GOLD : (Col)T_DARK)); Y += row; txt("OSCの例：/sitar/note 60 0.8　/sitar/bend 2.0　/sitar/chord 0 1　/sitar/param/jawari 70　/sitar/play", x, Y + row / 2, 13.5f, T_SUB, 0, w); }

    // ---- 棹と鍵盤 ----
    enum { FR = 24 };
    int neckBase() const { int r = (int)P(P_ROOT); return (r > 6 ? 48 : 60) + r - 7 + oct * 12; }
    float nx0 = 0, nx1 = 0, ny0 = 0, ny1 = 0;
    float fretX(float i) const { float eq = i / FR, re = (1 - powf(2, -i / 12.f)) / .75f; return nx0 + (nx1 - nx0) * (.62f * eq + .38f * re); }
    void play(float y, float h) {
        cv.rect(0, y, W, h, solid(T_DARK)); float sw = 104, rw = 104, g = 8, bh = (h - g * 5) / 4; pair(g, y + g, sw - g, bh, "棹", "鍵盤", keysView, A_VIEW, 0); pair(g, y + g * 2 + bh, sw - g, bh, "和音", "単音", P(P_MONO) > .5f, A_TOGGLE, P_MONO);
        float hw = (sw - g * 2) / 2; btn(g, y + g * 3 + bh * 2, hw, bh, "低", A_OCT, 0); btn(g * 2 + hw, y + g * 3 + bh * 2, hw, bh, "高", A_OCT, 1); char b[40]; snprintf(b, sizeof b, oct ? "%+dオクターブ" : "標準の高さ", oct); txt(b, g + (sw - g) / 2, y + g * 4 + bh * 3.5f, 12, T_SUB, 1);
        float px = W - rw, ph2 = (h - g * 3) / 2; for (int i = 0; i < 2; i++) { bool pr = pressed(Z_BTN, i ? A_TARAF : A_CHIK, 0); float Y = y + g + i * (ph2 + g); cv.rrect(px, Y, rw - g, ph2, 9, solid(pr ? (Col)T_GOLD : (Col)T_PANEL)); for (int k = 0; k < (i ? 9 : 3); k++) cv.rect(px + 14, Y + ph2 * .22f + k * (i ? 2.9f : 9.f), rw - g - 28, i ? .8f : 1.4f, solid(pr ? (Col)T_DARK : (Col)T_BRASS)); txt(i ? "共鳴弦" : "チカーリー", px + (rw - g) / 2, Y + ph2 * .78f, 13.5f, pr ? (Col)T_DARK : (Col)T_INK, 1); zone(px, Y, rw - g, ph2, Z_BTN, i ? A_TARAF : A_CHIK, 0); }
        nx0 = sw + g; nx1 = W - rw - g; ny0 = y + g; ny1 = y + h - g; if (keysView) keys(); else neckDraw(); }
    void neckTex(float w, float h) {
        int pw = (int)(w * cv.s), ph2 = (int)(h * cv.s); neckPx.resize(pw * ph2); if (neckPx.n < pw * ph2) return; neck.begin(neckPx.d, pw, ph2, pw, cv.s); Rng r;
        static float grain[512]; float a = 0; for (int y = 0; y < 512; y++) { a = a * .8f + r.next() * .2f; grain[y] = a; }
        for (int y = 0; y < ph2; y++) { float v = (float)y / ph2, edge = 1 - .55f * powf(fabsf(v * 2 - 1), 5); for (int x = 0; x < pw; x++) { float u = x / cv.s; float yy = v * 190 + 5 * sinf(u * .006f + v * 3) + 2 * sinf(u * .021f); int gi = (int)yy; float gf = yy - gi; float gg = grain[gi & 511] * (1 - gf) + grain[(gi + 1) & 511] * gf; float m = clampv(.42f + gg * 1.5f, 0.f, 1.f); Col c = mixc(0xFF3C150D, 0xFF7C3A22, m); neckPx[y * pw + x] = mixc(0xFF160705, c, edge); } } }
    int wheelNote(int i) const { return neckBase() + i; }
    bool inRaga(int note) const { int g = (int)P(P_RAGA), d = ((note - (int)P(P_ROOT)) % 12 + 12) % 12; for (int i = 0; i < 7; i++) if (kRaga[g][i] == d) return true; return false; }
    void neckDraw() {
        float w = nx1 - nx0, h = ny1 - ny0, key = w * 7919 + h + cv.s * 13; if (key != neckKey) { neckTex(w, h); neckKey = key; } if (neckPx.n) cv.blit(neck, nx0, ny0);
        cv.clip(nx0, ny0, w, h); static const char* deg[12] = {"サ", "レ♭", "レ", "ガ♭", "ガ", "マ", "マ♯", "パ", "ダ♭", "ダ", "ニ♭", "ニ"};
        float yb = ny0 + h * .80f; int hiF = -1; for (int i = 0; i < 10; i++) if (ptr[i].on && ptr[i].z.t == Z_NECK && ptr[i].note >= 0) hiF = ptr[i].base;
        // 共鳴弦(フレットの下)
        for (int i = 0; i < kTaraf; i++) { float e = clampv(loadf(core->e.dispT[i]) * 14, 0.f, 1.f), Y = ny0 + h * (.15f + .052f * i); cv.rect(nx0, Y + sinf(ph * 2.3f + i) * e * 1.4f, w, .7f + e, solid(rgba(mixc(0xFFB99A6A, 0xFFFFE7B0, e), .20f + .7f * e))); }
        for (int f = 1; f <= FR; f++) { float X = fretX((float)f), pX = fretX(f - 1.f); int note = wheelNote(f); bool in = inRaga(note), sa = ((note - (int)P(P_ROOT)) % 12 + 12) % 12 == 0; bool lit = note >= 0 && note < 128 && core->lit[note]; bool hold = f == hiF;
            if (lit || hold) cv.rect(pX + 3, ny0, X - pX - 5, h, lin(rgba(T_GOLD, .42f), rgba(T_GOLD, .10f), 0, ny0 + h * .3f, 0, ny1));
            Pt p[13]; float th = in ? 5.f : 3.2f; cv.reset(); for (int k = 0; k <= 12; k++) { float v = k / 12.f; p[k] = Pt{X + 3.5f * (4 * v * (1 - v)), ny0 + 4 + (h - 8) * v}; if (!k) cv.move(p[k].x - th / 2, p[k].y); else cv.line(p[k].x - th / 2, p[k].y); } for (int k = 12; k >= 0; k--) cv.line(p[k].x + th / 2, p[k].y); cv.fill(lin(in ? 0xFFF3D892 : 0xFFA58C5A, in ? 0xFF8F6A2C : 0xFF5F4B28, X - th, 0, X + th + 3, 0));
            if (in && X - pX > 13) { float c = (X + pX) / 2 + 1; if (sa) cv.circle(c, yb + 8, 12, solid(T_INK)); const char* t = deg[((note - (int)P(P_ROOT)) % 12 + 12) % 12]; txt(t, c, yb + 8, X - pX < 24 ? 11.f : 13.5f, sa ? 0xFF3C150D : rgba(T_INK, .92f), 1); } }
        // 弾く弦
        const float yy[5] = {.24f, .36f, .47f, .57f, .66f}, tk[5] = {1.5f, 2.f, 2.5f, 1.5f, 1.2f}; float pk = clampv(shownPeak * 7, 0.f, 1.f);
        float px = -1, pd = 0; for (int i = 0; i < 10; i++) if (ptr[i].on && ptr[i].z.t == Z_NECK && ptr[i].note >= 0) { px = clampv(ptr[i].x, nx0, nx1); pd = clampv(ptr[i].y - ptr[i].y0, -h * .3f, h * .45f); }
        for (int k = 4; k >= 0; k--) { float Y = ny0 + h * yy[k]; if (k == 0) { Pt q[65]; float A = pk * 5.5f; for (int i = 0; i <= 64; i++) { float X = nx0 + w * i / 64, d = 0; if (px >= 0) d = X < px ? pd * (X - nx0) / tmax(1.f, px - nx0) : pd * (nx1 - X) / tmax(1.f, nx1 - px); float u = px >= 0 ? clampv((X - px) / tmax(1.f, nx1 - px), 0.f, 1.f) : (X - nx0) / w; d += A * sinf(kPi * u) * sinf(ph * 9) + A * .4f * sinf(3 * kPi * u) * sinf(ph * 13 + 1); q[i] = Pt{X, Y + d}; } Pt sh[65]; for (int i = 0; i <= 64; i++) sh[i] = Pt{q[i].x, q[i].y + 5}; cv.ribbon(sh, 65, 2.5f, solid(0x55000000)); if (pk > .05f) cv.ribbon(q, 65, 2.f + A * .8f, solid(rgba(0xFFFFF3D0, .22f * pk))); cv.ribbon(q, 65, 2.f, solid(0xFFFFF6DE)); }
            else { cv.rect(nx0, Y + 4, w, tk[k], solid(0x44000000)); cv.rect(nx0, Y, w, tk[k], solid(k < 3 ? 0xFFD9A94E : 0xFFD8D6CE)); } }
        cv.noClip(); zone(nx0, ny0, w, h, Z_NECK); }
    int keyLo() const { return 48 + oct * 12; }
    static bool black(int n) { n %= 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }
    int keyAt(float x, float y) const { int lo = keyLo(); float ww = (nx1 - nx0) / 22; if (y < ny0 + (ny1 - ny0) * .6f) { int wi = 0; for (int n = lo; wi < 22; n++) { if (black(n)) { float c = nx0 + wi * ww; if (fabsf(x - c) < ww * .31f) return n; } else wi++; } } int wi = clampv((int)((x - nx0) / ww), 0, 21), n = lo; for (;; n++) if (!black(n) && wi-- == 0) return n; }
    void keys() {
        float ww = (nx1 - nx0) / 22, h = ny1 - ny0; int lo = keyLo(), wi = 0; for (int n = lo; wi < 22; n++) if (!black(n)) { bool on = n >= 0 && n < 128 && core->lit[n]; cv.rrect(nx0 + wi * ww + 1, ny0, ww - 2, h, 4, on ? solid(T_GOLD) : lin(0xFFE9DFC8, 0xFFFBF5E6, 0, ny0, 0, ny1)); if (n % 12 == 0) { char b[12]; snprintf(b, sizeof b, "C%d", n / 12 - 1); txt(b, nx0 + (wi + .5f) * ww, ny1 - 13, 12, 0xFF6B4A35, 1); } wi++; }
        wi = 0; for (int n = lo; wi < 22; n++) { if (black(n)) { bool on = n >= 0 && n < 128 && core->lit[n]; float c = nx0 + wi * ww; if (wi) cv.rrect(c - ww * .29f, ny0, ww * .58f, h * .6f, 3, on ? solid(T_GOLD) : lin(0xFF5A2A1C, 0xFF1E0B07, 0, ny0, 0, ny0 + h * .6f)); } else wi++; } zone(nx0, ny0, nx1 - nx0, h, Z_KEYS); }

    // ---- メニュー ----
    int menuCount() { switch (menu) { case M_PARAM: return kParams[menuParam].steps + 1; case M_PRESET: return kPresetCount; case M_MIN: return 1 + (pl.midiCount ? pl.midiCount(pl.ctx, false) : 0); case M_MOUT: return 1 + (pl.midiCount ? pl.midiCount(pl.ctx, true) : 0); case M_ETRACK: return song.tr.n + (song.tr.n < kMaxTracks); case M_ESNAP: return 9; case M_DEV: return DV_COUNT + 1; default: return 0; } }
    void devText(int i, char* b, int n) { if (i == 1) snprintf(b, (size_t)n, "使わない"); else if (i >= 2) snprintf(b, (size_t)n, "%s", kDevNames[i - 1]); else { int k = 0, f = 0; for (int d = 1; d < DV_COUNT; d++) if (core->devFound >> d & 1) { k++; if (!f) f = d; } if (!k) snprintf(b, (size_t)n, "自動"); else if (k == 1) snprintf(b, (size_t)n, "自動：%s", kDevNames[f]); else if (k == 2) { int g = f + 1; while (!(core->devFound >> g & 1)) g++; snprintf(b, (size_t)n, "自動：%s＋%s", kDevNames[f], kDevNames[g]); } else snprintf(b, (size_t)n, "自動：%s ほか%d台", kDevNames[f], k - 1); } }
    void menuText(int i, char* b, int n) { if (menu == M_DEV) { devText(i, b, n); return; } if (menu == M_ETRACK) { snprintf(b, (size_t)n, "%s", i < song.tr.n ? song.tr[i].name : "＋ 新しいトラック"); return; } if (menu == M_ESNAP) { snprintf(b, (size_t)n, "%s", kSnapN[i]); return; } if (menu == M_PARAM) snprintf(b, (size_t)n, "%s", kParams[menuParam].labels[i]); else if (menu == M_PRESET) snprintf(b, (size_t)n, "%s", kPresets[i].name); else if (i == 0) snprintf(b, (size_t)n, "%s", menu == M_MIN ? "すべて受ける" : "使わない"); else pl.midiName(pl.ctx, menu == M_MOUT, i - 1, b, n); }
    int menuCur() { return menu == M_DEV ? core->devSel : menu == M_ETRACK ? eTr : menu == M_ESNAP ? eSnap : menu == M_PARAM ? (int)(P(menuParam) + .5f) : menu == M_PRESET ? preset : menu == M_MIN ? midiIn : midiOut; }
    void drawMenu() {
        zones.clear(); cv.rect(0, 0, W, H, solid(0x88061214)); zone(0, 0, W, H, Z_POPBG); char b[128];
        if (menu == M_BPM) { float w = 270, h = 330, x = (W - w) / 2, y = (H - h) / 2, bw = (w - 50) / 3; cv.rrect(x, y, w, h, 12, solid(T_PANEL)); zone(x, y, w, h, Z_NONE); txt("テンポ（BPM 20〜400）", x + 18, y + 24, 14, T_SUB); cv.rrect(x + 15, y + 42, w - 30, 40, 7, solid(T_DARK));
            if (bpmFresh) { float tw = font.width(bpmTxt, 20, cv.s); cv.rrect(x + 24, y + 47, tw + 8, 30, 4, solid(rgba(T_GOLD, .38f))); } txt(bpmTxt, x + 28, y + 62, 20, T_INK); static const char* k[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", "消す"}; for (int i = 0; i < 12; i++) btn(x + 15 + (i % 3) * (bw + 10), y + 92 + (i / 3) * 45, bw, 38, k[i], A_BPMKEY, i, false, T_GOLD, 17); btn(x + 15, y + 274, w - 30, 42, "決定", A_BPMKEY, 12, true); return; }
        if (menu == M_IP) { float w = 270, h = 330, x = (W - w) / 2, y = (H - h) / 2, bw = (w - 50) / 3; cv.rrect(x, y, w, h, 12, solid(T_PANEL)); zone(x, y, w, h, Z_NONE); txt("送信先のIPアドレス", x + 18, y + 24, 14, T_SUB); cv.rrect(x + 15, y + 42, w - 30, 40, 7, solid(T_DARK)); snprintf(b, sizeof b, "%s", ip); txt(b, x + 28, y + 62, 20, T_INK); static const char* k[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", "消す"}; for (int i = 0; i < 12; i++) btn(x + 15 + (i % 3) * (bw + 10), y + 92 + (i / 3) * 45, bw, 38, k[i], A_IPKEY, i, false, T_GOLD, 17); btn(x + 15, y + 274, w - 30, 42, "決定", A_IPKEY, 12, true); return; }
        int n = menuCount(), cols = menu == M_ETRACK ? (n + 8) / 9 : n > 9 && menu == M_PARAM ? 2 : 1, rows = (n + cols - 1) / cols; float rh = 38, h = rows * rh + 12, w = tmin(W - 12, tmax(mw, cols * 150.f + 12)), x = clampv(mx, 6.f, W - w - 6), y; float maxh = H - 16; if (h > maxh) { rh = tmax(26.f, (maxh - 12) / rows); h = rows * rh + 12; } y = clampv(my, 8.f, tmax(8.f, H - h - 8));
        cv.rrect(x, y, w, h, 10, solid(0xFF2A5B5B)); int cur = menuCur(); for (int i = 0; i < n; i++) { float cw = (w - 12) / cols, X = x + 6 + (i / rows) * cw, Y = y + 6 + (i % rows) * rh; bool hv = !pl.android && hx >= X && hx < X + cw && hy >= Y && hy < Y + rh; if (i == cur || hv) cv.rrect(X, Y + 1, cw, rh - 2, 6, solid(i == cur ? (Col)T_GOLD : (Col)T_UP)); menuText(i, b, sizeof b); txt(b, X + 12, Y + rh / 2, 14.5f, i == cur ? (Col)T_DARK : (Col)T_INK, 0, cw - 20); zone(X, Y, cw, rh, Z_POPITEM, i); } }
    void progress() { zones.clear(); cv.rect(0, 0, W, H, solid(0xAA061214)); float w = 380, x = (W - w) / 2, y = H / 2 - 66; cv.rrect(x, y, w, 132, 12, solid(T_PANEL)); txt("音声を書き出しています", W / 2, y + 28, 16, T_INK, 1); cv.rrect(x + 24, y + 52, w - 48, 10, 5, solid(T_DARK)); float p = job.progress(); cv.rrect(x + 24, y + 52, tmax(10.f, (w - 48) * p), 10, 5, solid(T_GOLD)); btn(W / 2 - 60, y + 80, 120, 36, "中止", A_CANCEL); }

    // ---- 操作 ----
    int hit(float x, float y) { for (int i = zones.n - 1; i >= 0; i--) { const Zone& z = zones[i]; if (x >= z.x && x < z.x + z.w && y >= z.y && y < z.y + z.h) return i; } return -1; }
    void hover(float x, float y) { float X = x / ctl, Y = y / ctl; int a = hit(hx, hy), b = hit(X, Y); hx = X; hy = Y; if (a != b) dirty = true; }
    void down(int id, float x, float y) {
        if (id < 0 || id >= 10 || ctl <= 0) return; x /= ctl; y /= ctl; hx = x; hy = y; up(id); int k = hit(x, y); if (k < 0) return; Ptr& p = ptr[id]; p.on = true; p.z = zones[k]; p.x0 = p.x = x; p.y0 = p.y = y; p.note = -1; p.moved = false; dirty = true;
        switch (p.z.t) {
        case Z_EGRID: case Z_EKEYS: case Z_ERULER: case Z_EBAR: case Z_EVEL: editDown(id, p); break;
        case Z_KNOB: { int id_ = p.z.a; if (learn && !p.z.b) { learnSel = id_; core->lastCC = -1; p.on = false; break; } if (now - lastTap < 320 && lastTapParam == id_) { setPOnce(id_, kParams[id_].def); p.on = false; lastTapParam = -1; break; } lastTap = now; lastTapParam = id_; p.v0 = paramNorm(id_, P(id_)); if (pl.paramEdit) pl.paramEdit(pl.ctx, id_, 0, P(id_)); break; }
        case Z_TEMPO: p.v0 = tempo; break;
        case Z_SEEK: seekTo(x, p.z); break;
        case Z_CHOICE: if (p.z.a >= 1000) { if (p.z.a == 1000) pads[sel].root = (unsigned char)p.z.b; else pads[sel].type = (unsigned char)p.z.b; syncType(); padOn(sel, .8f); p.note = -2; } else setPOnce(p.z.a, (float)p.z.b); break;
        case Z_PAD: { int i = p.z.a; sel = i; syncType(); if (latch && latchPad == i) { padOff(); latchPad = -1; } else { padOn(i, .92f); if (latch) latchPad = i; } break; }
        case Z_NECK: { int f = fretAt(x); p.base = f; p.note = wheelNote(f); p.chan = kTouchChan + (id & 7); if (p.note < 28 || p.note > 100) { p.note = -1; break; } send(mk(C_BEND, 0, 0, p.chan, 0)); send(mk(C_NOTE, p.note, 0, p.chan, .84f)); break; }
        case Z_KEYS: keyDown(p, x, y, id); break;
        case Z_BTN: if (p.z.a == A_CHIK) send(mk(C_CHIK, 0, 0, 0, .85f)); else if (p.z.a == A_TARAF) send(mk(C_TARAF, 0, 0, 0, .85f)); break;
        default: break; } }
    void keyDown(Ptr& p, float x, float y, int id) { p.note = keyAt(x, y); p.chan = kTouchChan + (id & 7); if (p.note < 28 || p.note > 100) { p.note = -1; return; } bool b = black(p.note); float v = (y - ny0) / ((ny1 - ny0) * (b ? .6f : 1.f)); send(mk(C_NOTE, p.note, 0, p.chan, clampv(.45f + v * .55f, .4f, 1.f))); }
    int fretAt(float x) const { for (int f = 1; f <= FR; f++) if (x < fretX((float)f)) return f; return FR; }
    void seekTo(float x, const Zone& z) { int end = tmax(song.endTick(), PPQ * 16); float t = clampv((x - z.x) / z.w, 0.f, 1.f) * end; if (!recOn) send(mk(C_SEEK, 0, 0, 0, t)); }
    void padOn(int i, float v) { padLit = i; int r = pads[i].root; r += r >= 9 ? 36 : 48; send(mk(C_CHORD, r, pads[i].type, 0, v, 9000)); dirty = true; }
    // 画面で選んでいる種類を「1本指コード」にも使う
    void syncType() { float t = pads[sel].type; if (P(P_CHORDTYPE) != t) setPOnce(P_CHORDTYPE, t); }
    void padOff() { send(mk(C_CHORDOFF, 0, 0, 0, 0, 9000)); padLit = -1; dirty = true; }
    void moveTo(int id, float x, float y) {
        if (id < 0 || id >= 10 || !ptr[id].on) return; x /= ctl; y /= ctl; hx = x; hy = y; Ptr& p = ptr[id]; float ox = p.x; p.x = x; p.y = y; if (fabsf(x - p.x0) + fabsf(y - p.y0) > 6) p.moved = true; dirty = true; if (p.moved && p.z.t == Z_BTN && p.z.a == A_SMID && pl.dragFile) { p.on = false; dragMidi(); return; }
        switch (p.z.t) {
        case Z_EGRID: case Z_EKEYS: case Z_ERULER: case Z_EBAR: case Z_EVEL: editMove(id, p, ox); break;
        case Z_KNOB: { const ParamDef& d = kParams[p.z.a]; float n = p.z.b ? clampv((x - p.z.x) / p.z.w, 0.f, 1.f) : clampv(p.v0 + (p.y0 - y + (x - p.x0) * .5f) / 170.f, 0.f, 1.f); float v = d.lo + n * (d.hi - d.lo); if (d.steps) v = floorf(v + .5f); if (v != P(p.z.a)) setP(p.z.a, v); break; }
        case Z_TEMPO: if (p.moved && !tempoLocked()) setTempo(floorf(p.v0 + (p.y0 - y + x - p.x0) * .4f + .5f)); break;
        case Z_SEEK: if (fabsf(x - ox) > .5f) seekTo(x, p.z); break;
        case Z_NECK: if (p.note >= 0) { int f = fretAt(clampv(x, nx0, nx1 - 1)); float b = (float)(f - p.base) + clampv((fabsf(y - p.y0) - 5) / ((ny1 - ny0) * .42f), 0.f, 1.f) * 5.f; send(mk(C_BEND, 0, 0, p.chan, clampv(b, -12.f, 12.f))); } break;
        case Z_KEYS: if (y > ny0 - 20) { int n = keyAt(clampv(x, nx0, nx1 - 1), y); if (n != p.note && p.note >= 0) { int o = p.note; bool mono = P(P_MONO) > .5f; if (!mono) send(mk(C_NOTEOFF, o, 0, p.chan)); keyDown(p, clampv(x, nx0, nx1 - 1), y, id); if (mono) send(mk(C_NOTEOFF, o, 0, p.chan)); } } break;
        default: break; } }
    void up(int id) {
        if (id < 0 || id >= 10 || !ptr[id].on) return; Ptr p = ptr[id]; ptr[id].on = false; dirty = true; bool in = p.x >= p.z.x - 8 && p.x < p.z.x + p.z.w + 8 && p.y >= p.z.y - 8 && p.y < p.z.y + p.z.h + 8;
        switch (p.z.t) {
        case Z_EGRID: case Z_EKEYS: case Z_ERULER: case Z_EBAR: case Z_EVEL: editUp(id, p); break;
        case Z_KNOB: if (pl.paramEdit) pl.paramEdit(pl.ctx, p.z.a, 2, P(p.z.a)); break;
        case Z_NECK: case Z_KEYS: if (p.note >= 0) send(mk(C_NOTEOFF, p.note, 0, p.chan)); break;
        case Z_PAD: if (!latch) padOff(); break;
        case Z_CHOICE: if (p.note == -2) { if (latch && latchPad >= 0) latchPad = sel; else padOff(); } break;
        case Z_POPBG: menu = M_NONE; if (pl.netConfig && menuParam == -7) pl.netConfig(pl.ctx); break;
        case Z_TEMPO: if (!p.moved) openBpm(); break;
        case Z_POPITEM: if (in) pick(p.z.a); break;
        case Z_BTN: if (in) action(p.z.a, p.z.b, p.z); break;
        default: break; } }
    void wheel(float x, float y, float d) { x /= ctl; y /= ctl; int k = hit(x, y); if (k < 0) return; Zone z = zones[k]; if (edit && menu == M_NONE && (z.t == Z_EGRID || z.t == Z_EKEYS || z.t == Z_EBAR || z.t == Z_ERULER)) { if (z.t == Z_EGRID || z.t == Z_EKEYS) eTop += d * 3; else eX -= d * PPQ * 80 / eZoom; clampView(); dirty = true; return; } if (z.t == Z_KNOB) { const ParamDef& q = kParams[z.a]; float v = q.steps ? P(z.a) + (d > 0 ? 1 : -1) : P(z.a) + d * (q.hi - q.lo) * .02f; setPOnce(z.a, clampv(v, q.lo, q.hi)); } else if (z.t == Z_TEMPO && !clockIn) setTempo(tempo + (d > 0 ? 1 : -1)); else if (tab == 2) { trScroll += d > 0 ? -1 : 1; dirty = true; } }
    void pick(int i) { if (menu == M_ETRACK) { if (i >= song.tr.n) newTrack(); else eTr = i; loadEdit(); scrollToNotes(); menu = M_NONE; return; } if (menu == M_ESNAP) { eSnap = i; menu = M_NONE; return; } if (menu == M_DEV) { __atomic_store_n(&core->devSel, i, __ATOMIC_RELAXED); menu = M_NONE; return; } if (menu == M_PARAM) setPOnce(menuParam, (float)i); else if (menu == M_PRESET) usePreset(i); else if (menu == M_MIN) { midiIn = i; if (pl.midiSelect) pl.midiSelect(pl.ctx, false, i - 1); } else if (menu == M_MOUT) { midiOut = i; if (pl.midiSelect) pl.midiSelect(pl.ctx, true, i - 1); } menu = M_NONE; }
    void usePreset(int i) { preset = i; float t[P_COUNT]; for (int k = 0; k < P_COUNT; k++) t[k] = P(k); applyPreset(i, t); for (int k = 0; k < P_COUNT; k++) if (t[k] != P(k)) setPOnce(k, t[k]); }
    void togglePlay() { if (core->dispPlay) { stopAll(); } else { core->wantLoop = loop; core->metro = metro; if (empty() && !metro) { toast("再生する曲がありません"); return; } send(mk(C_PLAY, empty())); } }
    void stopAll() { send(mk(C_STOP)); if (recOn) { recOnPending(); } }
    void recOnPending() { stopRec(); }
    void toggleRec() { if (recOn) { send(mk(C_REC, 0)); stopRec(); if (song.ev.n == 0) send(mk(C_STOP)); } else { recBuf.clear(); RecMsg m; while (core->rec.pop(m)) {} recOn = true; if (empty()) send(mk(C_SEEK, 0, 0, 0, 0)); send(mk(C_REC, 1)); toast("録音中。演奏してください"); } }
    void action(int a, int b, const Zone& z) {
        switch (a) {
        case A_TAB: tab = b; if (edit) closeEdit(); if (b != 0) setLearn(false); break;
        case A_EDIT: if (edit) closeEdit(); else openEdit(b - 1); break; case A_ETOOL: eTool = b; break; case A_EUNDO: histStep(undoS, redoS); break; case A_EREDO: histStep(redoS, undoS); break; case A_EDEL: editDelete(); break;
        case A_EZOOM: { double c = eX + (gx1 - gx0) / eZoom * PPQ / 2; eZoom = clampv(eZoom * (b ? 1.4f : 1 / 1.4f), 6.f, 640.f); eX = c - (gx1 - gx0) / eZoom * PPQ / 2; clampView(); break; }
        case A_LEARN: setLearn(!learn); break; case A_UNLEARN: for (int i = 0; i < 128; i++) if (core->ccMap[i] == learnSel) core->ccMap[i] = -1; break; case A_UNLEARNALL: memset(core->ccMap, -1, sizeof core->ccMap); toast("つまみの割り当てをすべて解除しました"); break;
        case A_OUTMODE: core->outMode = (unsigned char)b; break; case A_PLAY: togglePlay(); break; case A_REC: toggleRec(); break; case A_PANIC: send(mk(C_PANIC)); padLit = latchPad = -1; break;
        case A_MENU: menu = (Menu)(b / 100); menuParam = menu == M_IP ? -7 : b % 100; mx = z.x; my = z.y + z.h + 4; mw = z.w; break;
        case A_TOGGLE: if (b == P_CHORDMODE && P(b) < .5f) syncType(); setPOnce(b, P(b) > .5f ? 0.f : 1.f); break; case A_VIEW: keysView = !keysView; break; case A_OCT: oct = clampv(oct + (b ? 1 : -1), -2, 2); break;
        case A_OPEN: pl.openFile(pl.ctx); break; case A_SMID: exportMidi(); break; case A_SWAV: exportWav(); break;
        case A_NEW: stopRec(); send(mk(C_STOP)); song.reset(tempo); snprintf(songName, sizeof songName, "新しい曲"); publish(false); break;
        case A_UNDO: { int k = -1; for (int i = 0; i < song.tr.n; i++) if (song.tr[i].rec) k = i; if (k < 0) toast("取り消せる録音がありません"); else { song.removeTrack(k); song.sort(); publish(true); toast("直前の録音を取り消しました"); } break; }
        case A_LOOP: loop = !loop; core->wantLoop = loop; break; case A_METRO: metro = !metro; core->metro = metro; break;
        case A_TRACK: if (b < song.tr.n) { song.tr[b].on = !song.tr[b].on; publish(true); } break; case A_TRSCROLL: trScroll += b ? 1 : -1; break;
        case A_RATE: wavRate = b; break; case A_BITS: wavBits = b; break; case A_NORM: wavNorm = !wavNorm; break;
        case A_LATCH: latch = !latch; if (!latch && latchPad >= 0) { padOff(); latchPad = -1; } break;
        case A_CLOCK: clockIn = !clockIn; core->followClock = clockIn; break; case A_SYNC: core->followHost = !core->followHost; break;
        case A_OSCIN: oscIn = !oscIn; if (pl.netConfig) pl.netConfig(pl.ctx); break; case A_OSCOUT: oscOut = !oscOut; if (pl.netConfig) pl.netConfig(pl.ctx); break;
        case A_BPMKEY: typing(b == 12 ? 13 : b == 11 ? 8 : "123456789.0"[b]); break;
        case A_IPKEY: { int n = (int)strlen(ip); if (b == 12) { menu = M_NONE; if (pl.netConfig) pl.netConfig(pl.ctx); } else if (b == 11) { if (n) ip[n - 1] = 0; } else if (n < 15) { ip[n] = "123456789.0"[b]; ip[n + 1] = 0; } break; }
        case A_PRESETSTEP: usePreset((preset + (b ? 1 : kPresetCount - 1)) % kPresetCount); break; case A_CANCEL: { job.end(); Vec<float> v; job.pcm.swap(v); toast("書き出しを中止しました"); break; } default: break; }
        dirty = true; }
    void setLearn(bool on) { learn = on; learnSel = -1; core->lastCC = -1; core->learning = on; }
    // ---- テンポの数値入力 ----
    bool tempoLocked() const { return clockIn || (pl.plugin && core->followHost); }
    void openBpm() { if (tempoLocked()) { toast(clockIn ? "MIDIクロックに合わせているため、テンポは変えられません" : "DAWのテンポに合わせています。「連携」タブで切り替えられます"); return; } snprintf(bpmTxt, sizeof bpmTxt, "%.1f", (double)tempo); int n = (int)strlen(bpmTxt); if (n > 2 && !strcmp(bpmTxt + n - 2, ".0")) bpmTxt[n - 2] = 0; bpmFresh = true; menu = M_BPM; menuParam = 0; dirty = true; }
    // 数値の入力欄が開いているときの文字入力。使ったら true
    bool typing(int c) {
        if (menu == M_IP) { int b = c >= '1' && c <= '9' ? c - '1' : c == '0' ? 10 : c == '.' ? 9 : c == 8 ? 11 : c == 13 || c == 27 ? 12 : -1; if (b >= 0) action(A_IPKEY, b, Zone()); return true; }
        if (menu != M_BPM) return false; dirty = true; int n = (int)strlen(bpmTxt);
        if (c == 27) { menu = M_NONE; return true; }
        if (c == 13) { float v = (float)atof(bpmTxt); if (!(v >= 20 && v <= 400)) { toast("20〜400の数字を入れてください"); bpmFresh = true; return true; } if (!bpmFresh) setTempo(v); menu = M_NONE; return true; }
        if (c == 8) { if (bpmFresh) bpmTxt[0] = 0; else if (n) bpmTxt[n - 1] = 0; bpmFresh = false; return true; }
        if ((c < '0' || c > '9') && c != '.') return true; if (bpmFresh) { bpmTxt[0] = 0; n = 0; bpmFresh = false; }
        const char* dot = strchr(bpmTxt, '.'); if (c == '.' ? (dot || !n) : dot ? strlen(dot) >= 2 : n >= 3) return true; bpmTxt[n] = (char)c; bpmTxt[n + 1] = 0; return true; }
    // パソコンのキーボード。c は大文字の英数字
    bool key(int c, bool dn) {
        if (c < 0 || c > 255) return false; if (c == ' ') { if (dn && !keyHeld[c]) togglePlay(); keyHeld[c] = dn; return true; }
        static const char* k = "ZSXDCVGBHNJMQ2W3ER5T6Y7UI9O0P"; const char* q = c ? strchr(k, c) : nullptr; if (!q) return false; int i = (int)(q - k); int note = keyLo() + i;
        if (dn && !keyHeld[c]) { keyHeld[c] = (unsigned char)(note + 1); send(mk(C_NOTE, note, 0, 38, .8f)); } else if (!dn && keyHeld[c]) { send(mk(C_NOTEOFF, keyHeld[c] - 1, 0, 38)); keyHeld[c] = 0; } return true; }

    // ---- OSC ---- 受信スレッドから呼ぶ
    static void pad4(unsigned char* b, int& n) { b[n++] = 0; while (n & 3) b[n++] = 0; }
    void oscIn_(const unsigned char* d, int n, int depth = 0) {
        if (n >= 16 && !memcmp(d, "#bundle", 8)) { if (depth > 3) return; int i = 16; while (i + 4 <= n) { unsigned l = (unsigned)d[i] << 24 | d[i + 1] << 16 | d[i + 2] << 8 | d[i + 3]; i += 4; if (l > (unsigned)(n - i)) return; oscIn_(d + i, (int)l, depth + 1); i += (int)l; } return; }
        int e = 0; while (e < n && d[e]) e++; if (e >= n || e < 2 || e > 60 || d[0] != '/') return; char ad[64]; memcpy(ad, d, (size_t)e + 1); int i = (e + 4) & ~3; float v[4] = {0, 0, 0, 0}; int nv = 0;
        if (i < n && d[i] == ',') { int t = i + 1; int te = i; while (te < n && d[te]) te++; if (te >= n) return; int j = (te + 4) & ~3; for (; t < te && nv < 4; t++) { if (d[t] == 'T') v[nv++] = 1; else if (d[t] == 'F') v[nv++] = 0; else if ((d[t] == 'i' || d[t] == 'f') && j + 4 <= n) { unsigned u = (unsigned)d[j] << 24 | d[j + 1] << 16 | d[j + 2] << 8 | d[j + 3]; j += 4; if (d[t] == 'i') v[nv++] = (float)(int)u; else memcpy(&v[nv++], &u, 4); } else break; } }
        for (int k = 0; k < 4; k++) if (!(v[k] > -1e6f && v[k] < 1e6f)) v[k] = 0;
        snprintf(lastMsg, sizeof lastMsg, "OSC %s", ad); dirty = true; if (strncmp(ad, "/sitar/", 7)) return; const char* a = ad + 7; auto S = [&](const Cmd& c) { core->net.push(c); };
        int nt = clampv((int)v[0], 0, 127); if (!strcmp(a, "note")) { float ve = nv > 1 ? (v[1] > 1 ? v[1] / 127 : v[1]) : .8f; if (ve > 0) S(mk(C_NOTE, nt, 0, 39, ve)); else S(mk(C_NOTEOFF, nt, 0, 39)); }
        else if (!strcmp(a, "noteoff")) S(mk(C_NOTEOFF, nt, 0, 39)); else if (!strcmp(a, "bend")) S(mk(C_BEND, 0, 0, 39, clampv(v[0], -12.f, 12.f)));
        else if (!strcmp(a, "chord")) { int r = nt; if (r < 12) r += r >= 9 ? 36 : 48; S(mk(C_CHORD, r, clampv((int)v[1], 0, CH_TYPES - 1), 0, nv > 2 ? clampv(v[2], .05f, 1.f) : .9f, 9001)); } else if (!strcmp(a, "chordoff")) S(mk(C_CHORDOFF, 0, 0, 0, 0, 9001));
        else if (!strcmp(a, "chikari")) S(mk(C_CHIK, 0, 0, 0, nv ? clampv(v[0], .05f, 1.f) : .8f)); else if (!strcmp(a, "taraf")) S(mk(C_TARAF, 0, 0, 0, nv ? clampv(v[0], .05f, 1.f) : .8f));
        else if (!strcmp(a, "play")) S(mk(C_PLAY)); else if (!strcmp(a, "stop")) S(mk(C_STOP)); else if (!strcmp(a, "panic")) S(mk(C_PANIC)); else if (!strcmp(a, "tempo") && nv) S(mk(C_TEMPO, 0, 0, 0, clampv(v[0], 20.f, 400.f)));
        else if (!strncmp(a, "param/", 6)) for (int p = 0; p < P_COUNT; p++) if (!strcmp(a + 6, kParams[p].key)) storef(core->e.p[p], clampv(kParams[p].steps ? floorf(v[0] + .5f) : v[0], kParams[p].lo, kParams[p].hi)); }
    static int oscOutMsg(const OutMsg& m, unsigned char* b) { int h = m.st & 0xF0, n = 0; const char* a; float v1 = m.d1, v2 = m.d2 / 127.f; int nv = 2; if (h == 0x90 && m.d2) a = "/sitar/note"; else if (h == 0x80 || h == 0x90) { a = "/sitar/noteoff"; nv = 1; } else if (h == 0xE0) { a = "/sitar/bend"; v1 = ((m.d2 << 7 | m.d1) - 8192) / 8192.f * 12; nv = 1; } else return 0;
        memcpy(b, a, strlen(a)); n = (int)strlen(a); pad4(b, n); b[n++] = ','; b[n++] = h == 0xE0 ? 'f' : 'i'; if (nv == 2) b[n++] = 'f'; pad4(b, n); auto be = [&](unsigned u) { for (int k = 24; k >= 0; k -= 8) b[n++] = (unsigned char)(u >> k); }; unsigned u; if (h == 0xE0) { memcpy(&u, &v1, 4); be(u); } else be((unsigned)m.d1); if (nv == 2) { memcpy(&u, &v2, 4); be(u); } return n; }
    void gotMidi(const unsigned char* m, int n, int dev = 0) { if (!n) return; if (m[0] < 0xF0) midiT = now; if (m[0] >= 0xF8) { core->midi.push(mk(C_MIDI, m[0])); return; } if (m[0] < 0x80 || m[0] >= 0xF0) return; core->midi.push(mk(C_MIDI, m[0], n > 1 ? m[1] & 127 : 0, n > 2 ? m[2] & 127 : 0, 0, dev)); int h = m[0] & 0xF0; if (h == 0x90) snprintf(lastMsg, sizeof lastMsg, "MIDI 音 %s%d", kNoteNames[(m[1] & 127) % 12], (m[1] & 127) / 12 - 1); else snprintf(lastMsg, sizeof lastMsg, "MIDI %02X %d %d", m[0], n > 1 ? m[1] : 0, n > 2 ? m[2] : 0); dirty = true; }
};
} // namespace st
