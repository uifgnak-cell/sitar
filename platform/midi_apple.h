// CoreMIDI (macOS)。他のアプリからは「Sitar」という仮想ポートに見える
#pragma once
#import <Foundation/Foundation.h>
#import <CoreMIDI/CoreMIDI.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
static MIDIClientRef mcli = 0; static MIDIPortRef pin = 0, pout = 0; static MIDIEndpointRef vin = 0, vout = 0, curOut = 0; static int inSel = -1; static std::atomic<bool> mchanged{false}; static std::mutex outMu;
static std::vector<MIDIEndpointRef> linked;
struct MidiParse { int dev = 0, st = 0, need = 2, have = 0, d1 = 0; bool syx = false;
    void put(int b) { unsigned char m[3]; if (b >= 0xF8) { m[0] = (unsigned char)b; app->gotMidi(m, 1, dev); return; } if (b >= 0x80) { syx = b == 0xF0; have = 0; if (b >= 0xF0) { st = 0; return; } st = b; int h = b & 0xF0; need = h == 0xC0 || h == 0xD0 ? 1 : 2; return; }
        if (syx || !st) return; if (need == 2 && !have) { d1 = b; have = 1; return; } m[0] = (unsigned char)st; m[1] = (unsigned char)(need == 1 ? b : d1); m[2] = (unsigned char)(need == 1 ? 0 : b); have = 0; app->gotMidi(m, need + 1, dev); } };
static MidiParse mparse[DV_COUNT];   // 機種ごと
static void midiRead(const MIDIPacketList* l, void*, void* src) { std::lock_guard<std::mutex> g(midiMu); int dv = (int)(intptr_t)src; if (dv < 0 || dv >= DV_COUNT) dv = 0; mparse[dv].dev = dv; const MIDIPacket* p = &l->packet[0]; for (UInt32 i = 0; i < l->numPackets; i++) { for (int k = 0; k < p->length; k++) mparse[dv].put(p->data[k]); p = MIDIPacketNext(p); } }
static void midiNotify(const MIDINotification* n, void*) { if (n->messageID == kMIDIMsgSetupChanged) mchanged = true; }
static std::string epName(MIDIEndpointRef e) { CFStringRef s = nullptr; char b[256] = ""; if (MIDIObjectGetStringProperty(e, kMIDIPropertyDisplayName, &s) == noErr && s) { CFStringGetCString(s, b, sizeof b, kCFStringEncodingUTF8); CFRelease(s); } return b; }
static std::vector<MIDIEndpointRef> eps(bool out) { std::vector<MIDIEndpointRef> v; ItemCount n = out ? MIDIGetNumberOfDestinations() : MIDIGetNumberOfSources(); for (ItemCount i = 0; i < n; i++) { MIDIEndpointRef e = out ? MIDIGetDestination(i) : MIDIGetSource(i); if (e && e != vin && e != vout) v.push_back(e); } return v; }
static void openIns() { if (!pin) return; for (auto e : linked) MIDIPortDisconnectSource(pin, e); linked.clear(); auto v = eps(false); for (size_t i = 0; i < v.size(); i++) if (inSel < 0 || inSel == (int)i) if (MIDIPortConnectSource(pin, v[i], (void*)(intptr_t)devOf(epName(v[i]).c_str())) == noErr) linked.push_back(v[i]); }
static int mCount(void*, bool out) { return (int)eps(out).size(); }
static void mName(void*, bool out, int i, char* b, int n) { auto v = eps(out); snprintf(b, (size_t)n, "%s", i < (int)v.size() ? epName(v[(size_t)i]).c_str() : ""); }
static void mSelect(void*, bool out, int i) { if (!out) { inSel = i; openIns(); return; } auto v = eps(true); std::lock_guard<std::mutex> g(outMu); curOut = i >= 0 && i < (int)v.size() ? v[(size_t)i] : 0; }
static bool midiSend(const OutMsg& m) { Byte buf[128]; MIDIPacketList* l = (MIDIPacketList*)buf; MIDIPacket* p = MIDIPacketListInit(l); int h = m.st & 0xF0; Byte d[3] = {m.st, m.d1, m.d2}; p = MIDIPacketListAdd(l, sizeof buf, p, 0, h == 0xC0 || h == 0xD0 ? 2 : 3, d); if (!p) return false; std::lock_guard<std::mutex> g(outMu); if (vout) MIDIReceived(vout, l); if (curOut && pout) MIDISend(pout, curOut, l); return true; }
static std::vector<std::string> inNames() { std::vector<std::string> v; for (auto e : eps(false)) v.push_back(epName(e)); return v; }
static bool midiOutOn() { return vout != 0 || curOut != 0; }
static void midiHotplug() { if (mchanged.exchange(false)) openIns(); }
static void midiPoll() {}
static void midiStart() {
    if (MIDIClientCreate(CFSTR("Sitar"), midiNotify, nullptr, &mcli) != noErr) { mcli = 0; return; } MIDIInputPortCreate(mcli, CFSTR("in"), midiRead, nullptr, &pin); MIDIOutputPortCreate(mcli, CFSTR("out"), &pout);
    if (MIDIDestinationCreate(mcli, CFSTR("Sitar"), midiRead, nullptr, &vin) != noErr) vin = 0; if (MIDISourceCreate(mcli, CFSTR("Sitar"), &vout) != noErr) vout = 0; openIns(); }
static void midiStop() { if (mcli) MIDIClientDispose(mcli); mcli = 0; vin = vout = curOut = 0; pin = pout = 0; }
