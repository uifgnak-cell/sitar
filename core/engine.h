// シタールの物理モデル
//  ・主弦/チカーリー弦: モード分解した鋼弦 + 湾曲した駒(ジャワリ)との衝突。
//    衝突は二次化エネルギー(SAV)法で陽的に解くので、設定によらず発散しない。
//  ・共鳴弦(タラブ): 13 本の遅延線。駒の振動で鳴る。
//  ・胴(トゥンバ): 並列共振器。最後に小さな残響。
#pragma once
#include "params.h"
namespace st {
typedef float v4 __attribute__((vector_size(16), aligned(16)));
inline v4 vset(float a) { return v4{a, a, a, a}; }
inline float vsum(v4 a) { return a[0] + a[1] + a[2] + a[3]; }

constexpr int kModes = 112, kMV = kModes / 4, kContacts = 12, kCV = kContacts / 4;
constexpr int kOver = 2;               // 弦だけ 2 倍のレートで解く
constexpr int kVoices = 12, kChik = 3, kTaraf = 13, kChans = 48;

struct StringModel {
    // モード並びの行列 phi[mode][contact]
    v4 q[kMV], qm[kMV], a[kMV], b[kMV], c[kMV], wOut[kMV], wEx[kMV], phi[kMV][kContacts];
    float bridge[kContacts];
    int nv = 0;                 // 使っているモードの 4 個組の数
    float psi = 0, Kc = 0, invM = 0;
    float freq = 0, L = 0.88f, fs = 48000;
    float curF = -1, curLoss = -1, curS1 = -1;
    float fgain = 0;

    void clear() { memset(q, 0, sizeof q); memset(qm, 0, sizeof qm); psi = 0; }

    // 弦長(押さえるフレット)で決まる部分
    void setup(float f, float sr, float jawari, float pos, float hardness, float mu) {
        fs = sr; freq = f;
        L = clampv(0.88f * 138.6f / f, 0.16f, 1.6f);
        float top = tmin(15500.f, sr / 2 * 0.43f);
        int nm = clampv((int)(top / f), 4, kModes);
        nv = (nm + 3) / 4;
        float m = mu * L * .5f; invM = 1.f / m;
        float T = 4 * L * L * f * f * mu;
        // 駒: 弦の端から約 2cm。放物面の丸みがジャワリの開き具合
        float wB = tmin(0.018f, L * 0.05f);
        float R = 0.045f * powf(70.f, jawari) * tmin(1.15f, .35f + L);      // 大きいほど平ら = 長く触れて唸る
        float dx = wB / kContacts;
        for (int j = 0; j < kContacts; j++) { float x = dx * (j + 1); bridge[j] = -x * x / (2 * R); }
        for (int j = 0; j < kContacts; j++) {
            float th = kPi * dx * (j + 1) / L, k2 = 2 * cosf(th), s0 = 0, s1 = sinf(th);
            for (int n = 0; n < nv * 4; n++) { ((float*)&phi[n / 4][j])[n & 3] = s1; float s2 = k2 * s1 - s0; s0 = s1; s1 = s2; }
        }
        Kc = 1.0e7f * dx;
        float width = 0.0012f + 0.010f * (1 - hardness) * (1 - hardness);
        for (int n = 0; n < nv * 4; n++) {
            float kn = (n + 1) * kPi / L;
            ((float*)&wEx[n / 4])[n & 3] = sinf(kn * pos * L) * expf(-.5f * kn * kn * width * width);
            ((float*)&wOut[n / 4])[n & 3] = T * kn;
        }
        fgain = T;
        curF = -1;
    }
    // 張力(ミーンド)と減衰で決まる部分
    void tune(float f, float s0, float s1) {
        if (fabsf(f - curF) < 1e-4f * f && s0 == curLoss && s1 == curS1) return;
        curF = f; curLoss = s0; curS1 = s1;
        float k = 1.f / fs, B = 2.2e-5f * (0.88f / L) * (0.88f / L);
        for (int n = 0; n < nv * 4; n++) {
            float h = (float)(n + 1), fn = f * h * sqrtf(1 + B * h * h);
            float sg = s0 + s1 * (fn * 1e-3f) + s1 * .22f * (fn * 1e-3f) * (fn * 1e-3f);
            float e = expf(-sg * k), aa, bb = e * e, cc = k * k * (1 + bb) * .5f;
            if (fn > fs * .47f) { aa = 0; bb = 0; cc = 0; }
            else aa = 2 * e * cosf(2 * kPi * fn * k);
            ((float*)&a[n / 4])[n & 3] = aa; ((float*)&b[n / 4])[n & 3] = bb; ((float*)&c[n / 4])[n & 3] = cc * invM;
        }
    }
    // 1 サンプル進め、駒にかかる力を返す
    inline float step(float fex) {
        v4 yv[kContacts];
        for (int j = 0; j < kContacts; j++) yv[j] = vset(0);
        for (int i = 0; i < nv; i++) for (int j = 0; j < kContacts; j++) yv[j] += phi[i][j] * q[i];
        float pen[kContacts], V2 = 0;
        for (int j = 0; j < kContacts; j++) { float p = bridge[j] - vsum(yv[j]); pen[j] = p > 0 ? p : 0; V2 += pen[j] * pen[j]; }
        v4 F = vset(fex), out = vset(0);
        float contact = 0;
        if (V2 > 1e-22f) {
            float root = sqrtf(Kc * V2), inv = 1.f / root;     // psi = sqrt(2V)
            float g[kContacts];
            for (int j = 0; j < kContacts; j++) g[j] = -Kc * pen[j] * inv;
            v4 gam[kMV], qs[kMV], S = vset(0), D = vset(0);
            for (int i = 0; i < nv; i++) {
                v4 s = vset(0);
                for (int j = 0; j < kContacts; j++) s += phi[i][j] * vset(g[j]);
                gam[i] = s;
                qs[i] = a[i] * q[i] - b[i] * qm[i] + c[i] * wEx[i] * F;
                S += s * s * c[i]; D += s * (qs[i] - qm[i]);
            }
            float Sq = vsum(S) * .25f;
            float p0 = psi + .02f * (root - psi);             // 補助変数のずれを実エネルギーへ戻す
            float p1 = (p0 * (1 - Sq) + .5f * vsum(D)) / (1 + Sq);
            float mean = .5f * (p0 + p1); v4 mv = vset(mean);
            for (int i = 0; i < nv; i++) {
                v4 n = qs[i] - c[i] * gam[i] * mv;
                qm[i] = q[i]; q[i] = n; out += wOut[i] * n;
            }
            float gs = 0; for (int j = 0; j < kContacts; j++) gs += g[j];
            contact = -gs * mean;
            psi = p1;
        } else {
            psi = 0;
            for (int i = 0; i < nv; i++) {
                v4 n = a[i] * q[i] - b[i] * qm[i] + c[i] * wEx[i] * F;
                qm[i] = q[i]; q[i] = n; out += wOut[i] * n;
            }
        }
        return vsum(out) - contact;
    }
};

struct Voice {
    StringModel s;
    bool on = false, held = false, sus = false, choke = false;
    int note = 0, chan = 0, exT = 0, exN = 0, delay = 0; uint32_t age = 0;
    float pitch = 0, target = 0, vel = 0, level = 0, exF = 0, noiseEnv = 0, nz = 0, gain = 1;
};

struct Taraf {
    enum { N = 4096 };
    float buf[N]; int w = 0; float len = 100, g = .99f, lp = 0, damp = .3f, y = 0, panL = .7f, panR = .7f, kick = 0, env = 0;
};
struct Reso { float b0 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set(float f, float q, float gain, float fs) { float r = expf(-kPi * f / q / fs); a1 = 2 * r * cosf(2 * kPi * f / fs); a2 = -r * r; b0 = gain * (1 - r * r) * .5f; }
    inline float run(float x) { float y = b0 * (x - z2x) + a1 * z1 + a2 * z2; z2x = z1x; z1x = x; z2 = z1; z1 = y; return y; }
    float z1x = 0, z2x = 0; };

struct Engine {
    float p[P_COUNT];                 // 実際の値 (UI からは storef)
    float fs = 48000;
    Voice v[kVoices]; Voice ch[kChik];
    Taraf t[kTaraf];
    Reso body[9]; float dcx = 0, dcy = 0, shelf = 0;
    float bend[kChans], bendS[kChans], mod[kChans]; bool pedal[kChans];
    uint32_t ageCtr = 0; Rng rng;
    float lfo = 0, vol = 0;
    int tRoot = -1, tRaga = -1; float tTune = 0, tDec = -1, tJust = -1;
    // 残響
    float rv[8][8192]; int rvLen[8]; int rvw = 0; float rvlp[8];
    // 描画用
    float dispT[kTaraf], dispPeak = 0;
    float drive = 0;
    unsigned char heldOrder[kChans][16]; int heldN[kChans];

    Engine() { for (int i = 0; i < P_COUNT; i++) p[i] = kParams[i].def; prepare(48000); }
    void prepare(float sr) {
        fs = sr; reset();
        static const float bf[9] = {98, 176, 262, 415, 640, 1080, 1850, 2900, 4300}, bq[9] = {5, 6, 5, 5, 4.5f, 5, 4, 3.5f, 3},
                           bg[9] = {.6f, .8f, .45f, .6f, .5f, .6f, .95f, 1.25f, .9f};
        for (int i = 0; i < 9; i++) body[i].set(tmin(bf[i], fs * .4f), bq[i], bg[i], fs);
        static const int rl[8] = {1031, 1327, 1523, 1777, 2039, 2383, 2659, 2971};
        for (int i = 0; i < 8; i++) rvLen[i] = tmin(8191, (int)(rl[i] * fs / 48000));
        tRoot = -1; vol = powf(10, p[P_VOLUME] / 20); if (p[P_VOLUME] <= -39.9f) vol = 0;
    }
    void reset() {
        for (int i = 0; i < kVoices; i++) { v[i].on = false; v[i].s.clear(); }
        for (int i = 0; i < kChik; i++) { ch[i].on = false; ch[i].s.clear(); }
        for (int i = 0; i < kTaraf; i++) { memset(t[i].buf, 0, sizeof t[i].buf); t[i].lp = t[i].y = t[i].kick = t[i].env = 0; dispT[i] = 0; }
        memset(rv, 0, sizeof rv); memset(rvlp, 0, sizeof rvlp);
        for (int i = 0; i < kChans; i++) { bend[i] = bendS[i] = mod[i] = 0; pedal[i] = false; heldN[i] = 0; }
        for (int i = 0; i < 9; i++) body[i].z1 = body[i].z2 = body[i].z1x = body[i].z2x = 0;
        dcx = dcy = shelf = drive = 0;
    }
    float hz(float note) const {
        float base = p[P_TUNE] * powf(2.f, (note - 69.f) / 12.f);
        if (p[P_JUST] > .5f) {
            static const float ju[12] = {0, 11.73f, 3.91f, 15.64f, -13.69f, -1.96f, -9.78f, 1.96f, 13.69f, -15.64f, 17.60f, -11.73f};
            float rel = note - p[P_ROOT]; float fl = floorf(rel); int i0 = (((int)fl) % 12 + 12) % 12; float fr = rel - fl;
            base *= powf(2.f, (ju[i0] * (1 - fr) + ju[(i0 + 1) % 12] * fr) / 1200.f);
        }
        return base;
    }
    void retuneTaraf() {
        int r = (int)p[P_ROOT], g = (int)p[P_RAGA];
        if (r == tRoot && g == tRaga && p[P_TUNE] == tTune && p[P_TARAF_DECAY] == tDec && p[P_JUST] == tJust) return;
        tRoot = r; tRaga = g; tTune = p[P_TUNE]; tDec = p[P_TARAF_DECAY]; tJust = p[P_JUST];
        int base = 48 + r; if (r > 6) base -= 12;
        float t60 = 1.2f * powf(9.f, tDec * .01f);
        for (int i = 0; i < kTaraf; i++) { // ニの低音から2オクターブ弱
            int deg = i - 1 + 7, note = base - 12 + 12 * (deg / 7) + kRaga[g][deg % 7];
            Taraf& s = t[i]; float f = hz((float)note);
            s.damp = .28f;
            float w = 2 * kPi * f / fs, d = s.damp;   // ループ内ローパスの位相遅れを差し引く
            float ph = atan2f(d * sinf(w), 1 - d * cosf(w)) / w;
            s.len = fs / f - ph; s.g = powf(10, -3.f / (t60 * f));
            float a = ((i * 5) % kTaraf) / (float)(kTaraf - 1); s.panL = cosf(a * kPi * .5f); s.panR = sinf(a * kPi * .5f);
        }
    }
    void start(Voice& o, int note, float vel, int chan, bool chik) {
        o.on = true; o.held = true; o.sus = false; o.choke = false; o.note = note; o.chan = chan; o.vel = vel; o.age = ++ageCtr;
        o.s.clear();
        float f = hz((float)note);
        float jaw = p[P_JAWARI] * .01f; if (chik) jaw = tmin(1.f, jaw * .5f + .35f);
        float pos = p[P_PLUCKPOS] * .01f * (1 + .06f * rng.next());
        float hard = clampv(p[P_HARDNESS] * .01f * (.65f + .35f * vel) + .04f * rng.next(), 0.f, 1.f);
        float d = clampv(0.46f - 0.0042f * (note - 36), 0.20f, 0.52f) * 1e-3f; // 低い音ほど太い弦
        o.s.setup(f, fs * kOver, jaw, pos, hard, 7850 * kPi * d * d * .25f);
        o.pitch = o.target = (float)note;
        o.exN = (int)(fs * (.0011f + .0035f * (1 - hard))); o.exT = 0;
        // 指で引いた変位 amp[m] に相当する力
        float amp = 0.0024f * (.12f + .88f * vel * vel) * tmin(1.f, o.s.L / .5f);
        o.exF = amp * o.s.fgain / (o.s.L * pos * (1 - pos));
        // 音域とジャワリによる音量差をならす
        static const float gt[12] = {10, 9, 6, 2, -.5f, -1, 1, 2.5f, 4, .5f, -2, -4};
        float gx = clampv((note - 30) / 6.f, 0.f, 10.99f); int gi = (int)gx; float db = gt[gi] + (gt[gi + 1] - gt[gi]) * (gx - gi);
        if (!chik) db += 5.f * jaw * jaw + 1.5f * (1 - jaw) * (1 - jaw) - 5;
        o.gain = powf(10, db / 20);
        o.noiseEnv = vel; o.nz = 0; o.level = 1;
    }
    Voice* alloc() {
        for (int i = 0; i < kVoices; i++) if (!v[i].on) return &v[i];
        Voice* b = &v[0]; float bs = 1e9f;
        for (int i = 0; i < kVoices; i++) { float s = v[i].level * (v[i].held ? 4.f : 1.f) + 1e-7f * (float)(v[i].age); if (s < bs) { bs = s; b = &v[i]; } }
        return b;
    }
    void noteOn(int note, float vel, int chan) {
        if (vel <= 0) { noteOff(note, chan); return; }
        note = clampv(note, 0, 127); vel = tmin(vel, 1.f);
        if (note == 24) { chikari(vel); return; }     // C1 / D1 はキースイッチ
        if (note == 26) { strumTaraf(vel); return; }
        note = clampv(note, 28, 100);
        int& hn = heldN[chan];
        if (p[P_MONO] > .5f && chan != 40) {
            for (int i = 0; i < kVoices; i++) if (v[i].on && v[i].chan == chan && v[i].held && !v[i].choke && fabsf(v[i].target - note) <= 12.f) {
                if (hn < 16) heldOrder[chan][hn++] = (unsigned char)note;
                v[i].target = (float)note; v[i].note = note; return;   // 押さえたまま次の音 → 弦を引く
            }
        }
        for (int i = 0; i < kVoices; i++) if (v[i].on && !v[i].choke && ((v[i].note == note) || (p[P_MONO] > .5f && chan != 40 && v[i].chan == chan))) v[i].choke = true;
        hn = 0; heldOrder[chan][hn++] = (unsigned char)note;
        start(*alloc(), note, vel, chan, false);
    }
    void noteOff(int note, int chan) {
        note = clampv(note, 28, 100);
        if (p[P_MONO] > .5f && chan != 40) {
            int& hn = heldN[chan]; int k = 0;
            for (int i = 0; i < hn; i++) if (heldOrder[chan][i] != note) heldOrder[chan][k++] = heldOrder[chan][i];
            hn = k;
            if (hn > 0) { for (int i = 0; i < kVoices; i++) if (v[i].on && v[i].held && !v[i].choke && v[i].chan == chan && v[i].note == note) { v[i].note = heldOrder[chan][hn - 1]; v[i].target = v[i].note; } return; }
        }
        for (int i = 0; i < kVoices; i++) if (v[i].on && v[i].held && v[i].note == note && v[i].chan == chan) { if (pedal[chan]) v[i].sus = true; else v[i].held = false; }
    }
    void setPedal(bool d, int chan) { pedal[chan] = d; if (!d) for (int i = 0; i < kVoices; i++) if (v[i].chan == chan && v[i].sus) { v[i].sus = false; v[i].held = false; } }
    void allOff(bool hard, int c0 = 0, int c1 = kChans) {
        for (int i = 0; i < kVoices; i++) if (v[i].chan >= c0 && v[i].chan < c1) { v[i].held = v[i].sus = false; if (hard) v[i].choke = true; }
        for (int i = c0; i < c1; i++) { heldN[i] = 0; pedal[i] = false; }
        if (hard) for (int i = 0; i < kChik; i++) ch[i].choke = true;
    }
    void chikari(float vel) {
        int r = 60 + (int)p[P_ROOT]; if (p[P_ROOT] > 6) r -= 12;
        const int nt[3] = {r + 12, r, r - 5};  // 高いサ、サ、パ
        for (int i = 0; i < 3; i++) { start(ch[i], nt[i], vel * (i == 2 ? .5f : .75f), 0, true); ch[i].delay = (int)(i * .007f * fs); }
    }
    void strumTaraf(float vel) { for (int i = 0; i < kTaraf; i++) t[i].kick = -(float)i * .055f * fs - 1; tVel = vel; }
    float tVel = 0;

    void updateVoice(Voice& o, int n, bool chik) {
        float dt = n / fs, target = o.target;
        float gl = p[P_GLIDE] * .001f;
        o.pitch += (target - o.pitch) * (1 - expf(-dt * 3.2f / gl));
        float pit = o.pitch;
        if (!chik) pit += bendS[o.chan] + mod[o.chan] * .55f * (.5f - .5f * cosf(lfo));
        float dec = p[chik ? P_DECAY : P_DECAY] * .01f;
        float s0 = 2.0f * powf(.2f, dec), s1 = .55f * powf(.2f, dec);
        if (!o.held && !chik) { float r = p[P_RELEASE] * .01f; if (r < .995f) { float k = powf(.02f, r) * 22.f; s0 += k; s1 += k * .12f; } }
        if (o.choke) { s0 += 140; s1 += 25; }
        o.s.tune(hz(pit) * pitchFix(o), s0, s1);
    }
    float pitchFix(const Voice&) const { return 1.f; }

    inline float runVoice(Voice& o, float noiseAmt, float& pk) {
        if (o.delay > 0) { o.delay--; return 0; }
        float F = 0;
        if (o.exT < o.exN) { float x = (float)o.exT / o.exN; F = -o.exF * (.5f - .5f * cosf(kPi * x)); o.exT++;
            F *= 1 + noiseAmt * .5f * rng.next(); }
        float y = 0; for (int k = 0; k < kOver; k++) y += o.s.step(F); y *= o.gain / kOver;
        if (o.noiseEnv > 1e-4f) { float w = rng.next(); o.nz += .45f * (w - o.nz); y += (w - o.nz) * o.noiseEnv * noiseAmt * 1.1f; o.noiseEnv *= 1 - 260.f / fs; }
        float ay = fabsf(y); if (ay > pk) pk = ay;
        return y;
    }
    // 出力は加算ではなく上書き
    void render(float* L, float* R, int n) {
        while (n > 0) { int m = tmin(n, 32); block(L, R, m); L += m; R += m; n -= m; }
    }
    void block(float* L, float* R, int n) {
        retuneTaraf();
        float dt = n / fs;
        lfo += 2 * kPi * p[P_VIBRATO] * dt; if (lfo > 2 * kPi) lfo -= 2 * kPi;
        for (int i = 0; i < kChans; i++) bendS[i] += (bend[i] - bendS[i]) * (1 - expf(-dt / .004f));
        float mainB[32], chB[32]; memset(mainB, 0, sizeof mainB); memset(chB, 0, sizeof chB);
        float nz = p[P_NOISE] * .01f, peak = 0;
        for (int i = 0; i < kVoices; i++) if (v[i].on) {
            Voice& o = v[i]; updateVoice(o, n, false); float pk = 0;
            for (int k = 0; k < n; k++) mainB[k] += runVoice(o, nz, pk);
            o.level = tmax(pk, o.level * expf(-dt / .08f));
            if (o.exT >= o.exN && o.level < 2e-4f) o.on = false;
            if (!(o.level < 1e4f)) { o.on = false; o.s.clear(); memset(mainB, 0, sizeof mainB); }
        }
        for (int i = 0; i < kChik; i++) if (ch[i].on) {
            Voice& o = ch[i]; updateVoice(o, n, true); float pk = 0;
            for (int k = 0; k < n; k++) chB[k] += runVoice(o, nz, pk);
            if (o.delay <= 0) { o.level = tmax(pk, o.level * expf(-dt / .08f)); if (o.exT >= o.exN && o.level < 2e-4f) o.on = false; }
        }
        float cg = p[P_CHIKARI] * .011f, tg = p[P_TARAF] * .01f, bg = p[P_BODY] * .01f, rg = p[P_REVERB] * .01f, wd = p[P_WIDTH] * .01f;
        tg = tg * tg * 1.6f;
        float vt = p[P_VOLUME] <= -39.9f ? 0.f : powf(10, p[P_VOLUME] / 20), vs = 1 - expf(-1.f / (.01f * fs));
        float kickS = 0.0009f * fs, tiltA = 1 - expf(-2 * kPi * 1500.f / fs);
        for (int k = 0; k < n; k++) {
            float x = (mainB[k] + chB[k] * cg) * .5f;
            float hp = x - dcx + .9975f * dcy; dcx = x; dcy = hp; x = hp;
            shelf += tiltA * (x - shelf); x = .42f * x + 1.05f * (x - shelf);   // 響板は高い成分ほどよく放射する
            // 共鳴弦
            float dl = 0, dr = 0, in = x * .020f;
            for (int i = 0; i < kTaraf; i++) {
                Taraf& s = t[i];
                float ex = in;
                if (s.kick < 0) { s.kick += 1; if (s.kick >= 0) s.kick = 1; }
                else if (s.kick > 0) { ex += rng.next() * .22f * tVel; s.kick += 1; if (s.kick > kickS) s.kick = 0; }
                float a = s.y > 0 ? s.y : 0; float d = s.len - tmin(a * 3.f, 1.2f); // 振幅で駒に巻きつき実効長が縮む
                float rp = (float)s.w - d; if (rp < 0) rp += Taraf::N; int i0 = (int)rp; float fr = rp - i0;
                float y0 = s.buf[(i0 - 1) & (Taraf::N - 1)], y1 = s.buf[i0 & (Taraf::N - 1)], y2 = s.buf[(i0 + 1) & (Taraf::N - 1)], y3 = s.buf[(i0 + 2) & (Taraf::N - 1)];
                float c1 = .5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2 * y2 - .5f * y3, c3 = .5f * (y3 - y0) + 1.5f * (y1 - y2);
                float r = ((c3 * fr + c2) * fr + c1) * fr + y1;
                s.lp = r * (1 - s.damp) + s.lp * s.damp;
                s.y = ex + s.lp * s.g; s.buf[s.w] = s.y; s.w = (s.w + 1) & (Taraf::N - 1);
                dl += s.y * s.panL; dr += s.y * s.panR;
                float e = fabsf(s.y); s.env += (e - s.env) * (e > s.env ? .02f : .0002f);
            }
            float mid = (dl + dr) * .5f, sd = (dl - dr) * .5f * wd;
            float dryM = x + mid * tg * .9f;
            float bo = 0; for (int i = 0; i < 9; i++) bo += body[i].run(dryM);
            float m = dryM * (1 - .45f * bg) + bo * bg * 1.35f;
            float l = m + sd * tg * 1.5f, r = m - sd * tg * 1.5f;
            // 残響 (8 本の遅延 + アダマール)
            float wl = 0, wr = 0;
            if (rg > 0.0005f) {
                float o[8], s = 0; for (int i = 0; i < 8; i++) { float y = rv[i][(rvw - rvLen[i]) & 8191]; rvlp[i] += .55f * (y - rvlp[i]); o[i] = rvlp[i]; s += o[i]; }
                s *= .25f; for (int i = 0; i < 8; i++) rv[i][rvw] = (i & 1 ? r : l) * .35f + (o[i] - s) * .86f;
                rvw = (rvw + 1) & 8191;
                wl = o[0] + o[2] - o[4] + o[6]; wr = o[1] - o[3] + o[5] + o[7];
            }
            vol += (vt - vol) * vs;
            l = (l + wl * rg * .8f) * vol; r = (r + wr * rg * .8f) * vol;
            // ごく緩い頭打ち
            l = soft(l); r = soft(r);
            L[k] = l; R[k] = r; float ap = tmax(fabsf(l), fabsf(r)); if (ap > peak) peak = ap;
        }
        for (int i = 0; i < kTaraf; i++) storef(dispT[i], t[i].env);
        storef(dispPeak, tmax(peak, dispPeak * expf(-dt / .15f)));
    }
    static inline float soft(float x) { float a = fabsf(x); if (a < .8f) return x; float y = .8f + .2f * tanhf((a - .8f) * 5.f); return x < 0 ? -y : y; }
};
} // namespace st
