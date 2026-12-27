    // ---- 音符の編集 ---- (App の一部)
    bool edit = false; int eTr = 0, eTool = 0, eSnap = 4, eVel = 96, eLen = 480; double eX = 0; float eZoom = 60, eTop = 84; Vec<ENote> en; Vec<EAtt> ea; Vec<Song*> undoS, redoS;
    float gx0 = 0, gx1 = 0, gy0 = 0, gy1 = 0; int eAct = 0, eId = -1, eGrab = -1, eId2 = -1; double eT0 = 0; float eP0 = 0, eDist = 1, eZ0 = 60, eMidX = 0, eMidY = 0, eTop0 = 0; double eX0 = 0; bool eChanged = false; int eHear = -1; double eHearT = 0;
    enum { ELO = 24, EHI = 101 };
    float rowH() const { return pl.android ? 20.f : 15.f; }
    float tx(double t) const { return gx0 + (float)((t - eX) * eZoom / PPQ); }
    double xt(float x) const { return eX + (x - gx0) * PPQ / eZoom; }
    float py(int n) const { return gy0 + (eTop - n) * rowH(); }
    int yp(float y) const { return (int)ceilf(eTop - (y - gy0) / rowH()); }
    static int snapT(double t, int g) { return (int)(floor(t / g + .5) * g); }
    int eEnd() const { int e = tmax(song.endTick(), PPQ * 16); for (int i = 0; i < en.n; i++) e = tmax(e, en[i].tick + en[i].len); return e + PPQ * 16; }
    void clampView() { float rows = (gy1 - gy0) / rowH(); eTop = clampv(eTop, tmin((float)EHI, ELO + rows - 1), (float)EHI); double vis = (gx1 - gx0) / eZoom * PPQ, mx = eEnd() - vis; eX = clampv(eX, 0.0, tmax(0.0, mx)); }
    void scrollToNotes() { int hi = 0, lo = 127, f = 1 << 30; for (int i = 0; i < en.n; i++) { f = tmin(f, en[i].tick); if (en[i].n < 28) continue; hi = tmax(hi, (int)en[i].n); lo = tmin(lo, (int)en[i].n); } eTop = hi ? tmax((lo + hi) / 2.f + 8, hi + 2.f) : 79.f; if (en.n) eX = tmax(0, f - PPQ); else eX = 0; }
    void clearHist() { for (int i = 0; i < undoS.n; i++) delete undoS[i]; for (int i = 0; i < redoS.n; i++) delete redoS[i]; undoS.clear(); redoS.clear(); }
    void newTrack() { if (song.tr.n >= kMaxTracks) { toast("トラックは64本までです"); return; } int k = 1; for (int i = 0; i < song.tr.n; i++) if (!strncmp(song.tr[i].name, "手書き", 9)) k++; char b[48]; snprintf(b, sizeof b, "手書き %d", k); eTr = song.addTrack(b); publish(true); }
    void openEdit(int t) { stopRec(); clearHist(); if (!song.tr.n) newTrack(); if (t < 0) for (t = 0; t < song.tr.n - 1 && !(song.tr[t].on && song.tr[t].notes); t++) {} eTr = clampv(t, 0, song.tr.n - 1); edit = true; eAct = E_NONE; eId = eId2 = -1; loadEdit(); scrollToNotes(); if (!en.n) eTool = 1; }
    void closeEdit() { edit = false; hearOff(); clearHist(); en.clear(); ea.clear(); }
    void loadEdit() {
        en.clear(); ea.clear(); eTr = clampv(eTr, 0, tmax(0, song.tr.n - 1)); Vec<int> open; // 鳴っている音符
        for (int i = 0; i < song.ev.n; i++) { const Ev& e = song.ev[i]; if (e.tr != eTr) continue; int h = e.st & 0xF0, c = e.st & 15;
            if (h == 0x90 && e.d2) { open.push(en.n); en.push(ENote{e.tick, 240, 0, 0, e.d1, e.d2, (unsigned char)c, 0, false, false}); continue; }
            if (h == 0x80 || h == 0x90) { for (int k = 0; k < open.n; k++) { ENote& q = en[open[k]]; if (q.n == e.d1 && q.ch == c) { q.len = tmax(1, e.tick - q.tick); for (int m = k; m + 1 < open.n; m++) open[m] = open[m + 1]; open.n--; break; } } continue; }
            ea.push(EAtt{e, -1, 0}); }
        // 音の途中のベンドと揺れは、その音符と一緒に動かす
        int last[16]; for (int i = 0; i < 16; i++) last[i] = -1; int j = 0; for (int i = 0; i < ea.n; i++) { int h = ea[i].e.st & 0xF0; if (h != 0xE0 && !(h == 0xB0 && ea[i].e.d1 == 1)) continue; int t = ea[i].e.tick, c = ea[i].e.st & 15; while (j < en.n && en[j].tick < t - PPQ * 64) j++; int own = last[c]; if (own < 0 || t >= en[own].tick + en[own].len) { own = -1; for (int k = j; k < en.n && en[k].tick <= t; k++) if (en[k].ch == c && t <= en[k].tick + en[k].len) own = k; } last[c] = own; if (own >= 0) { ea[i].note = own; ea[i].rel = t - en[own].tick; } } }
    void commit() {
        undoS.push(new Song(song)); if (undoS.n > 40) { delete undoS[0]; for (int i = 1; i < undoS.n; i++) undoS[i - 1] = undoS[i]; undoS.n--; } for (int i = 0; i < redoS.n; i++) delete redoS[i]; redoS.clear();
        int k = 0; for (int i = 0; i < song.ev.n; i++) if (song.ev[i].tr != eTr) song.ev[k++] = song.ev[i]; song.ev.n = k;
        for (int i = 0; i < en.n; i++) { if (en[i].len <= 0) continue; for (int m = 0; m < en.n; m++) if (m != i && en[m].len > 0 && en[m].n == en[i].n && en[m].ch == en[i].ch) { if (en[m].tick == en[i].tick && m < i) { en[m].len = 0; } else if (en[m].tick > en[i].tick && en[m].tick < en[i].tick + en[i].len) en[i].len = en[m].tick - en[i].tick; } }
        for (int i = 0; i < en.n; i++) if (en[i].len > 0) { const ENote& q = en[i]; song.ev.push(Ev{q.tick, (unsigned char)(0x90 | q.ch), q.n, q.v, (unsigned char)eTr}); song.ev.push(Ev{q.tick + q.len, (unsigned char)(0x80 | q.ch), q.n, 0, (unsigned char)eTr}); }
        for (int i = 0; i < ea.n; i++) { Ev e = ea[i].e; if (ea[i].note >= 0) { const ENote& q = en[ea[i].note]; if (q.len <= 0) continue; e.tick = q.tick + ea[i].rel; } song.ev.push(e); }
        song.sort(); reselect(); publish(true); }
    void reselect() { Vec<ENote> s; for (int i = 0; i < en.n; i++) if (en[i].sel && en[i].len > 0) s.push(en[i]); loadEdit(); for (int i = 0; i < s.n; i++) for (int k = 0; k < en.n; k++) if (en[k].tick == s[i].tick && en[k].n == s[i].n && en[k].ch == s[i].ch) en[k].sel = true; }
    void histStep(Vec<Song*>& from, Vec<Song*>& to) { if (!from.n) { toast("これ以上戻せません"); return; } Song* s = from[--from.n]; to.push(new Song(song)); song = *s; delete s; loadEdit(); publish(true); }
    void editDelete() { bool any = false; for (int i = 0; i < en.n; i++) if (en[i].sel) { en[i].len = 0; any = true; } if (any) commit(); else toast("消す音符を選んでください"); }
    void editKey(int k) { if (!edit || menu != M_NONE) return; if (k == 0) editDelete(); else if (k == 1) histStep(undoS, redoS); else if (k == 2) histStep(redoS, undoS); else for (int i = 0; i < en.n; i++) en[i].sel = true; dirty = true; }
    void hear(int n, int v) { hearOff(); if (n < 28 && n != 24 && n != 26) return; eHear = n; if (n == 24) send(mk(C_CHIK, 0, 0, 0, v / 127.f)); else if (n == 26) send(mk(C_TARAF, 0, 0, 0, v / 127.f)); else core->ui.push(mk(C_NOTE, n, 0, 37, v / 127.f)); }
    void hearOff() { if (eHear >= 28) send(mk(C_NOTEOFF, eHear, 0, 37)); eHear = -1; }
    int noteAt(float x, float y, bool& edge) const { int p = yp(y); float tol = pl.android ? 8.f : 2.f; edge = false; for (int i = en.n - 1; i >= 0; i--) if (en[i].len > 0 && en[i].n == p) { float a = tx(en[i].tick), b = tmax(a + 6, tx(en[i].tick + en[i].len)); if (x >= a - tol && x <= b + tol) { float g = tmin(pl.android ? 16.f : 8.f, (b - a) * .35f); edge = x > b - g; return i; } } return -1; }
    void grab(int i, int act, float x) { eAct = act; eGrab = i; eT0 = xt(x); eP0 = (float)en[i].n; eChanged = false; for (int k = 0; k < en.n; k++) { en[k].t0 = en[k].tick; en[k].l0 = en[k].len; en[k].n0 = en[k].n; } }
    void eraseAt(float x, float y) { bool e; int i = noteAt(x, y, e); if (i >= 0) { en[i].len = 0; eChanged = true; } }
    void editDown(int id, Ptr& p) {
        if (p.z.t == Z_ERULER) { rulerSeek(p.x); return; } if (p.z.t == Z_EBAR) { eX0 = eX; return; } if (p.z.t == Z_EVEL) { p.v0 = 0; setVel(p); return; }
        if (p.z.t == Z_EKEYS) { eTop0 = eTop; hear(yp(p.y), eVel); return; }
        if (eId >= 0 && ptr[eId].on && eId != id) { // 2 本目の指: 編集を取りやめて表示を動かす
            if (eAct == E_MOVE || eAct == E_SIZE || eAct == E_BOX || eAct == E_ERASE) loadEdit(); eAct = E_PINCH; eId2 = id; const Ptr& a = ptr[eId]; eDist = tmax(30.f, fabsf(a.x - p.x)); eZ0 = eZoom; eMidX = (a.x + p.x) / 2; eMidY = (a.y + p.y) / 2; eT0 = xt(eMidX); eTop0 = eTop; hearOff(); return; }
        eId = id; eId2 = -1; eAct = E_NONE; bool edge; int i = noteAt(p.x, p.y, edge);
        if (eTool == 2) { grabAll(); eAct = E_ERASE; eraseAt(p.x, p.y); return; }
        if (i >= 0) { if (!en[i].sel) { for (int k = 0; k < en.n; k++) en[k].sel = false; en[i].sel = true; } eVel = en[i].v; eLen = en[i].len; grab(i, edge ? E_SIZE : E_MOVE, p.x); if (!edge) hear(en[i].n, en[i].v); return; }
        for (int k = 0; k < en.n; k++) { en[k].was = false; en[k].sel = false; }
        if (eTool == 1) { int n = yp(p.y); if (n < ELO || n >= EHI) return; int g = kSnapT[eSnap]; int t = tmax(0, (int)(floor(xt(p.x) / g) * g)); if (en.n >= 60000) return; en.push(ENote{t, tmax(eLen, g > 1 ? tmin(g, eLen) : 60), 0, 0, (unsigned char)n, (unsigned char)eVel, newCh(), 0, true, false}); grab(en.n - 1, E_SIZE, tx(t + en[en.n - 1].len)); eChanged = true; hear(n, eVel); }
        else { eAct = E_BOX; eT0 = xt(p.x); eP0 = p.y; } }
    void grabAll() { eChanged = false; }
    unsigned char newCh() const { return en.n ? en[0].ch : (unsigned char)0; }
    void rulerSeek(float x) { if (!recOn) send(mk(C_SEEK, 0, 0, 0, (float)tmax(0.0, xt(clampv(x, gx0, gx1))))); }
    void setVel(Ptr& p) { eVel = clampv((int)((p.x - p.z.x) / p.z.w * 126 + 1.5f), 1, 127); for (int i = 0; i < en.n; i++) if (en[i].sel && en[i].v != eVel) { en[i].v = (unsigned char)eVel; p.v0 = 1; } }
    void editMove(int id, Ptr& p, float ox) {
        switch (p.z.t) { case Z_ERULER: rulerSeek(p.x); return; case Z_EVEL: setVel(p); return; case Z_EKEYS: if (p.moved) { hearOff(); eTop = eTop0 + (p.y - p.y0) / rowH(); clampView(); } return;
        case Z_EBAR: eX = eX0 + (p.x - p.x0) / (gx1 - gx0) * eEnd(); clampView(); return; default: break; }
        if (eAct == E_PINCH) { if (id != eId && id != eId2) return; const Ptr &a = ptr[eId], &b = ptr[eId2]; eZoom = clampv(eZ0 * tmax(30.f, fabsf(a.x - b.x)) / eDist, 6.f, 640.f); eX = eT0 - ((a.x + b.x) / 2 - gx0) * PPQ / eZoom; eTop = eTop0 + ((a.y + b.y) / 2 - eMidY) / rowH(); clampView(); return; }
        if (id != eId) return; int g = kSnapT[eSnap]; (void)ox;
        if (eAct == E_ERASE) { eraseAt(p.x, p.y); return; }
        if (eAct == E_BOX) { double a = tmin(eT0, xt(p.x)), b = tmax(eT0, xt(p.x)); int hi = yp(tmin(eP0, p.y)), lo = yp(tmax(eP0, p.y)); for (int i = 0; i < en.n; i++) en[i].sel = en[i].tick < b && en[i].tick + en[i].len > a && en[i].n <= hi && en[i].n >= lo; return; }
        if (!p.moved || eGrab < 0 || eGrab >= en.n) return; double dt = xt(p.x) - eT0; const ENote& G = en[eGrab];
        if (eAct == E_SIZE) { int nl = snapT(G.t0 + G.l0 + dt, g) - G.t0 - G.l0; for (int i = 0; i < en.n; i++) if (en[i].sel) { int l = tmax(tmin(tmax(g, 30), en[i].l0), en[i].l0 + nl); if (l != en[i].len) { en[i].len = l; eChanged = true; } } eLen = G.len; }
        else if (eAct == E_MOVE) { int d = snapT(G.t0 + dt, g) - G.t0; if (fabsf(p.x - p.x0) < 5) d = 0; int dn = yp(p.y) - yp(p.y0); for (int i = 0; i < en.n; i++) if (en[i].sel) { d = tmax(d, -en[i].t0); dn = clampv(dn, ELO - (int)en[i].n0, EHI - 1 - (int)en[i].n0); } int was = G.n; for (int i = 0; i < en.n; i++) if (en[i].sel) { int t = en[i].t0 + d, n = en[i].n0 + dn; if (t != en[i].tick || n != en[i].n) eChanged = true; en[i].tick = t; en[i].n = (unsigned char)n; } if (G.n != was) hear(G.n, G.v); } }
    void editUp(int id, const Ptr& p) {
        hearOff(); if (p.z.t == Z_EVEL) { if (p.v0 > 0) commit(); return; } if (p.z.t != Z_EGRID) return;
        if (eAct == E_PINCH) { if (id == eId || id == eId2) { eAct = E_NONE; eId = eId2 = -1; } return; } if (id != eId) return; bool c = eChanged && (eAct == E_MOVE || eAct == E_SIZE || eAct == E_ERASE); eAct = E_NONE; eId = -1; eChanged = false; if (c) commit(); }
    // 右クリックで音符を消す
    void rightClick(float x, float y) { x /= ctl; y /= ctl; if (!edit || menu != M_NONE || eAct != E_NONE) return; int k = hit(x, y); if (k < 0 || zones[k].t != Z_EGRID) return; eChanged = false; eraseAt(x, y); if (eChanged) commit(); eChanged = false; }
    void drawEdit(float top) {
        float y = top + 6, h = 34, x = 14; char b[64]; btn(x, y, 58, h, "完了", A_EDIT, 0, true); x += 66; drop(x, y, 124, h, eTr < song.tr.n ? song.tr[eTr].name : "", M_ETRACK, 0); x += 132;
        static const char* tn[3] = {"選ぶ", "描く", "消す"}; for (int i = 0; i < 3; i++) { btn(x, y, 48, h, tn[i], A_ETOOL, i, eTool == i, T_BRASS); x += 50; } x += 6; btn(x, y, 56, h, "戻す", A_EUNDO); x += 60; btn(x, y, 70, h, "やり直す", A_EREDO, 0, false, T_GOLD, 13); x += 78; btn(x, y, 84, h, "選択を消す", A_EDEL, 0, false, T_GOLD, 13); x += 92;
        drop(x, y, 104, h, kSnapN[eSnap], M_ESNAP, 0); x += 112; btn(x, y, 34, h, "－", A_EZOOM, 0); x += 38; btn(x, y, 34, h, "＋", A_EZOOM, 1); x += 42;
        float vw = tmin(170.f, W - 14 - x); cv.rrect(x, y, vw, h, 7, solid(T_DARK)); cv.rrect(x, y, tmax(14.f, vw * eVel / 127.f), h, 7, solid(T_UP)); snprintf(b, sizeof b, "強さ %d", eVel); txt(b, x + vw / 2, y + h / 2, 13, T_INK, 1); zone(x, y, vw, h, Z_EVEL);
        gx0 = 72; gx1 = W - 14; gy0 = y + h + 28; gy1 = H - 30; float rh = rowH(); clampView(); float ry = gy0 - 20;
        if (core->dispPlay && eAct == E_NONE) { double q = loadf(core->dispPos), vis = (gx1 - gx0) / eZoom * PPQ; if (q < eX || q > eX + vis * .92) { eX = q - vis * .08; clampView(); } }
        cv.rect(gx0, ry, gx1 - gx0, 20, solid(T_DARK)); cv.clip(14, gy0, W - 28, gy1 - gy0); int nHi = tmin((int)ceilf(eTop), (int)EHI - 1), nLo = tmax((int)ELO, nHi - (int)((gy1 - gy0) / rh) - 2);
        for (int n = nHi; n >= nLo; n--) { float Y = py(n); bool bk = black(n); cv.rect(gx0, Y, gx1 - gx0, rh - .7f, solid(n < 28 && n != 24 && n != 26 ? 0xFF0D2224 : bk ? 0xFF132F31 : (Col)T_PANEL)); cv.rect(14, Y, 56, rh - .7f, solid(eHear == n ? (Col)T_GOLD : bk ? 0xFF3A190F : 0xFFF0E6D0)); Col tc = bk && eHear != n ? 0xFFE9D9B8 : 0xFF3A190F; if (n == 24 || n == 26) txt(n == 24 ? "チカーリー" : "共鳴弦", 42, Y + rh / 2, 10.5f, tc, 1); else if (n >= 28) { snprintf(b, sizeof b, "%s%d", kNoteNames[n % 12], n / 12 - 1); txt(b, 66, Y + rh / 2, n % 12 == 0 ? 12.f : 10.5f, n % 12 == 0 ? tc : rgba(tc, .62f), 2); } }
        cv.noClip(); cv.clip(gx0, ry, gx1 - gx0, gy1 - ry); int g = tmax(120, kSnapT[eSnap] == 1 ? 240 : kSnapT[eSnap]); while (g * eZoom / PPQ < 9) g *= 2; if (g > PPQ * 4) while (g * eZoom / PPQ > 40 && g > PPQ * 4) g /= 2;
        for (long t = (long)(eX / g) * g; tx((double)t) < gx1; t += g) { bool bar = t % (PPQ * 4) == 0, beat = t % PPQ == 0; cv.rect(tx((double)t), bar ? ry : gy0, 1, gy1 - ry, solid(bar ? 0xFF6B8F88 : beat ? 0xFF35605F : 0xFF234A4A)); }
        int bs = PPQ * 4; while (bs * eZoom / PPQ < 34) bs *= 2; for (long t = (long)(eX / bs) * bs; tx((double)t) < gx1; t += bs) { snprintf(b, sizeof b, "%d", (int)(t / (PPQ * 4)) + 1); txt(b, tx((double)t) + 4, ry + 10, 12, T_SUB); }
        cv.noClip(); cv.clip(gx0, gy0, gx1 - gx0, gy1 - gy0); double tEnd = xt(gx1);
        for (int i = 0; i < song.ev.n && song.ev[i].tick < tEnd; i++) { const Ev& e = song.ev[i]; if (e.tr == eTr || (e.st & 0xF0) != 0x90 || !e.d2 || e.tick < eX - PPQ * 8 || !song.tr[e.tr].on) continue; int j = i + 1; while (j < song.ev.n && j < i + 200 && !(song.ev[j].tr == e.tr && song.ev[j].d1 == e.d1 && ((song.ev[j].st & 0xF0) == 0x80 || (song.ev[j].st & 0xF0) == 0x90))) j++; int te = j < song.ev.n ? song.ev[j].tick : e.tick + 240; cv.rect(tx(e.tick), py(e.d1) + rh * .3f, tmax(2.f, tx(te) - tx(e.tick)), rh * .4f, solid(rgba(T_SUB, .28f))); }
        for (int i = 0; i < en.n; i++) { const ENote& q = en[i]; if (q.len <= 0 || q.tick > tEnd) continue; float a = tx(q.tick), c = tmax(a + 5, tx(q.tick + q.len)); if (c < gx0) continue; float Y = py(q.n); if (Y > gy1 || Y + rh < gy0) continue; Col cl = mixc(0xFF8A5A34, T_BRASS, q.v / 110.f); cv.rrect(a + .5f, Y + 1, c - a - 1, rh - 2.7f, 3, solid(q.sel ? (Col)T_GOLD : cl)); if (q.sel) cv.frame(a + .5f, Y + 1, c - a - 1, rh - 2.7f, 3, 1.5f, T_INK); if (c - a > 12) cv.rect(c - 4, Y + 4, 1.5f, rh - 8.7f, solid(0x99301208)); }
        for (int i = 0; i < ea.n; i++) if ((ea[i].e.st & 0xF0) == 0xE0 && ea[i].note >= 0) { const ENote& q = en[ea[i].note]; if (q.len <= 0) continue; float X = tx(q.tick + ea[i].rel); if (X < gx0 || X > gx1) continue; float s = ((ea[i].e.d2 << 7 | ea[i].e.d1) - 8192) / 8192.f * 12; cv.rect(X - 1, py(q.n) + rh / 2 - s * rh - 1, 2.2f, 2.2f, solid(T_INK)); } // ミーンドの曲線
        if (eAct == E_BOX && eId >= 0 && ptr[eId].on) { float a = tx(eT0), c = ptr[eId].x, d = ptr[eId].y; cv.rect(tmin(a, c), tmin(eP0, d), fabsf(c - a), fabsf(d - eP0), solid(rgba(T_INK, .16f))); }
        float X = tx(loadf(core->dispPos)); if (X >= gx0) cv.rect(X - 1, gy0, 2, gy1 - gy0, solid(T_RED)); cv.noClip(); if (X >= gx0 && X <= gx1) cv.tri(X - 6, ry + 8, X + 6, ry + 8, X, ry + 19, T_RED);
        zone(gx0, ry, gx1 - gx0, 20, Z_ERULER); zone(gx0, gy0, gx1 - gx0, gy1 - gy0, Z_EGRID); zone(14, gy0, 56, gy1 - gy0, Z_EKEYS);
        float by = H - 24, bw = gx1 - gx0, E = (float)eEnd(), a = (float)eX / E * bw, l = tmax(30.f, bw * (bw / eZoom * PPQ) / E); cv.rrect(gx0, by, bw, 14, 7, solid(T_DARK)); cv.rrect(gx0 + tmin(a, bw - l), by, tmin(l, bw), 14, 7, solid(T_UP)); zone(gx0, by - 6, bw, 28, Z_EBAR);
        if (!en.n) txt(eTool == 1 ? "押すと音符が入ります" : "「描く」を選ぶと音符を入れられます", (gx0 + gx1) / 2, (gy0 + gy1) / 2, 15, T_SUB, 1); }
