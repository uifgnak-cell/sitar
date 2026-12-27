// 曲データと標準 MIDI ファイル (SMF)
#pragma once
#include "base.h"
namespace st {
constexpr int PPQ = 960;
struct Ev { int tick; unsigned char st, d1, d2, tr; };
struct Tempo { int tick; float bpm; };
struct Track { char name[64]; bool on; int notes; bool rec; };
constexpr int kMaxTracks = 64;
inline bool validUtf8(const char* s) {
    const unsigned char* p = (const unsigned char*)s;
    while (*p) { int n = *p < 0x80 ? 0 : (*p >> 5) == 6 ? 1 : (*p >> 4) == 14 ? 2 : (*p >> 3) == 30 ? 3 : -1; if (n < 0 || *p < 0x20) return false; p++; while (n--) if ((*p++ & 0xC0) != 0x80) return false; }
    return true;
}
struct Song {
    Vec<Ev> ev; Vec<Tempo> tempo; Vec<Track> tr;
    Song() { reset(120); }
    void reset(float bpm) { ev.clear(); tr.clear(); tempo.clear(); tempo.push(Tempo{0, bpm}); }
    int endTick() const { return ev.n ? ev[ev.n - 1].tick : 0; }
    int addTrack(const char* n, bool on = true, bool rec = false) {
        if (tr.n >= kMaxTracks) return tr.n - 1;
        Track t; memset(&t, 0, sizeof t); snprintf(t.name, sizeof t.name, "%s", n);
        if (!validUtf8(t.name)) { int k = (int)strlen(t.name); while (k > 0 && !validUtf8(t.name) && k > (int)strlen(n) - 4) t.name[--k] = 0; if (!validUtf8(t.name)) snprintf(t.name, sizeof t.name, "トラック %d", tr.n + 1); }
        t.on = on; t.rec = rec; tr.push(t); return tr.n - 1;
    }
    static int rank(const Ev& e) { int s = e.st & 0xF0; return (s == 0x80 || (s == 0x90 && e.d2 == 0)) ? 0 : s == 0x90 ? 2 : 1; }
    static int cmp(const Ev& a, const Ev& b) { if (a.tick != b.tick) return a.tick < b.tick ? -1 : 1; return rank(a) - rank(b); }
    void sort() { // 安定マージソート
        Vec<Ev> t; t.resize(ev.n); if (t.n < ev.n) return;
        for (int w = 1; w < ev.n; w *= 2) {
            for (int i = 0; i < ev.n; i += 2 * w) { int a = i, m = tmin(i + w, ev.n), b = m, e = tmin(i + 2 * w, ev.n), k = i; while (a < m || b < e) t[k++] = (b >= e || (a < m && cmp(ev[a], ev[b]) <= 0)) ? ev[a++] : ev[b++]; }
            ev.swap(t);
        }
        for (int i = 0; i < tr.n; i++) tr[i].notes = 0;
        for (int i = 0; i < ev.n; i++) if ((ev[i].st & 0xF0) == 0x90 && ev[i].d2 && ev[i].tr < tr.n) tr[ev[i].tr].notes++;
    }
    void removeTrack(int k) {
        int n = 0; for (int i = 0; i < ev.n; i++) { Ev e = ev[i]; if (e.tr == k) continue; if (e.tr > k) e.tr--; ev[n++] = e; } ev.n = n;
        for (int i = k; i + 1 < tr.n; i++) tr[i] = tr[i + 1];
        if (k < tr.n) tr.n--;
    }
    float bpmAt(double tick) const { float b = tempo.n ? tempo[0].bpm : 120; for (int i = 0; i < tempo.n && tempo[i].tick <= tick; i++) b = tempo[i].bpm; return b; }
    double seconds(int tick, float rate) const { double s = 0; for (int i = 0; i < tempo.n; i++) { int a = tempo[i].tick, b = i + 1 < tempo.n ? tmin(tempo[i + 1].tick, tick) : tick; if (a >= tick) break; s += (b - a) * 60.0 / PPQ / (tempo[i].bpm * rate); } return s; }

    // ---- 読み込み ----
    struct Rd { const unsigned char* p; int n, i; bool ok = true;
        int u8() { if (i >= n) { ok = false; return 0; } return p[i++]; }
        unsigned be(int k) { unsigned v = 0; while (k--) v = v << 8 | (unsigned)u8(); return v; }
        unsigned var() { unsigned v = 0; for (int k = 0; k < 4; k++) { int c = u8(); v = v << 7 | (c & 127); if (!(c & 128)) break; } return v; } };
    const char* load(const unsigned char* d, int n) { // 成功なら nullptr、失敗なら理由
        Song s; s.tempo.clear();
        Rd r{d, n, 0};
        if (n > 20 && !memcmp(d, "RIFF", 4)) { r.i = 20; if (memcmp(d + 20, "MThd", 4)) return "MIDIデータが見つかりません"; }
        if (r.n - r.i < 14 || memcmp(r.p + r.i, "MThd", 4)) return "MIDIファイルではありません";
        r.i += 4; int hl = (int)r.be(4), hs = r.i, fmt = (int)r.be(2), nt = (int)r.be(2), div = (int)r.be(2);
        if (hl < 6 || hl > n) return "ヘッダーが壊れています";
        r.i = hs + hl; double scale; bool smpte = div & 0x8000;
        if (smpte) { int fps = 256 - (div >> 8), sub = div & 255; if (fps == 29) fps = 30; scale = (double)PPQ * 2 / tmax(1, fps * sub); } else scale = (double)PPQ / tmax(1, div);
        double base = 0;
        for (int t = 0; t < nt && r.i + 8 <= n; t++) {
            bool isT = !memcmp(r.p + r.i, "MTrk", 4); r.i += 4; unsigned len = r.be(4);
            if (len > (unsigned)(n - r.i)) len = (unsigned)(n - r.i);
            if (!isT) { r.i += (int)len; t--; continue; }
            Rd k{r.p + r.i, (int)len, 0}; r.i += (int)len;
            double tick = base; int run = 0; char name[64] = "";
            int map[16]; for (int i = 0; i < 16; i++) map[i] = -1; int one = -1;
            while (k.i < k.n && k.ok) {
                tick += k.var() * scale; if (tick > 2.0e9) return "曲が長すぎます";
                int b = k.u8(); if (!k.ok) break;
                if (b == 0xFF) { int ty = k.u8(); unsigned l = k.var(); if (l > (unsigned)(k.n - k.i)) break; const unsigned char* q = k.p + k.i; k.i += (int)l;
                    if (ty == 0x2F) break;
                    if (ty == 3 && l) { int m = tmin((int)l, 63); memcpy(name, q, (size_t)m); name[m] = 0; if (one >= 0 && fmt != 0) { Song x; x.addTrack(name); if (validUtf8(name)) memcpy(s.tr[one].name, x.tr[0].name, 64); } }
                    if (ty == 0x51 && l == 3 && !smpte) { int us = q[0] << 16 | q[1] << 8 | q[2]; if (us > 0) s.tempo.push(Tempo{(int)(tick + .5), clampv(6.0e7f / (float)us, 5.f, 990.f)}); }
                    continue; }
                if (b == 0xF0 || b == 0xF7) { unsigned l = k.var(); if (l > (unsigned)(k.n - k.i)) break; k.i += (int)l; continue; }
                int d1; if (b & 0x80) { run = b; d1 = k.u8(); } else { if (!run) break; d1 = b; }
                int h = run & 0xF0, c = run & 15; if (h == 0xF0) break;
                int d2 = (h == 0xC0 || h == 0xD0) ? 0 : k.u8(); if (!k.ok) break;
                int& tk = fmt == 0 ? map[c] : one;
                if (tk < 0) { char nm[80]; if (fmt == 0) snprintf(nm, sizeof nm, "チャンネル %d", c + 1); else if (name[0]) snprintf(nm, sizeof nm, "%s", name); else snprintf(nm, sizeof nm, "トラック %d", s.tr.n + 1); tk = s.addTrack(nm, c != 9); }
                s.ev.push(Ev{(int)(tick + .5), (unsigned char)run, (unsigned char)(d1 & 127), (unsigned char)(d2 & 127), (unsigned char)tk});
            }
            if (fmt == 2) base = tick;
        }
        if (!s.ev.n) return "音符が入っていません";
        for (int i = 1; i < s.tempo.n; i++) for (int j = i; j > 0 && s.tempo[j].tick < s.tempo[j - 1].tick; j--) { Tempo x = s.tempo[j]; s.tempo[j] = s.tempo[j - 1]; s.tempo[j - 1] = x; }
        if (!s.tempo.n || s.tempo[0].tick > 0) { Vec<Tempo> v; v.push(Tempo{0, 120}); v.append(s.tempo.d, s.tempo.n); s.tempo.swap(v); }
        s.sort();
        ev.swap(s.ev); tempo.swap(s.tempo); tr.swap(s.tr); return nullptr;
    }
    // ---- 書き出し ---- onlyOn: オンのトラックだけ
    static void be(Vec<unsigned char>& o, unsigned v, int k) { while (k--) o.push((unsigned char)(v >> (8 * k))); }
    static void var(Vec<unsigned char>& o, unsigned v) { unsigned char b[5]; int n = 0; b[n++] = v & 127; while (v >>= 7) b[n++] = (v & 127) | 128; while (n--) o.push(b[n]); }
    static void meta(Vec<unsigned char>& o, int ty, const void* p, int n) { o.push(0xFF); o.push((unsigned char)ty); var(o, (unsigned)n); o.append((const unsigned char*)p, n); }
    void save(Vec<unsigned char>& o, float rate, bool onlyOn, const char* title) const {
        o.clear(); int nt = 1; for (int i = 0; i < tr.n; i++) if (tr[i].on || !onlyOn) nt++;
        o.append((const unsigned char*)"MThd", 4); be(o, 6, 4); be(o, 1, 2); be(o, (unsigned)nt, 2); be(o, PPQ, 2);
        auto trk = [&](auto fn) { o.append((const unsigned char*)"MTrk", 4); int at = o.n; be(o, 0, 4); fn(); var(o, 0); meta(o, 0x2F, "", 0); unsigned l = (unsigned)(o.n - at - 4); for (int i = 0; i < 4; i++) o[at + i] = (unsigned char)(l >> (24 - 8 * i)); };
        trk([&] { var(o, 0); meta(o, 3, title, (int)strlen(title)); int last = 0;
            for (int i = 0; i < tempo.n; i++) { int us = (int)(6.0e7f / (tempo[i].bpm * rate) + .5f); unsigned char b[3] = {(unsigned char)(us >> 16), (unsigned char)(us >> 8), (unsigned char)us}; var(o, (unsigned)(tempo[i].tick - last)); last = tempo[i].tick; meta(o, 0x51, b, 3); } });
        for (int t = 0; t < tr.n; t++) if (tr[t].on || !onlyOn) trk([&] { var(o, 0); meta(o, 3, tr[t].name, (int)strlen(tr[t].name)); int last = 0;
            for (int i = 0; i < ev.n; i++) if (ev[i].tr == t) { const Ev& e = ev[i]; var(o, (unsigned)(e.tick - last)); last = e.tick; o.push(e.st); o.push(e.d1); int h = e.st & 0xF0; if (h != 0xC0 && h != 0xD0) o.push(e.d2); } });
    }
};
} // namespace st
