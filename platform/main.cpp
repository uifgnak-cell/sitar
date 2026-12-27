// 単体アプリ (Windows / Linux / macOS / iOS)
#include "io_common.h"
#include <algorithm>
#ifdef _WIN32
#include "view_win.h"
#include <mmsystem.h>
#include <iphlpapi.h>
typedef SOCKET Sock;
#define BADSOCK INVALID_SOCKET
#else
#ifdef __APPLE__
#include <TargetConditionals.h>
#if TARGET_OS_IPHONE
#define ST_IOS 1
#else
#include "view_mac.h"
#endif
#else
#include "view_x11.h"
#include <alsa/asoundlib.h>
#endif
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <poll.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <fcntl.h>
typedef int Sock;
#define BADSOCK (-1)
#define closesocket close
#endif
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
using namespace st;

static Core* core; static App* app; static Files files; static std::mutex midiMu; static std::atomic<bool> quit{false};
#ifdef __APPLE__
#include "files_apple.h"
#endif
void Files::cOpen(void* c) { ((Files*)c)->open(); }
void Files::cSave(void* c, const char* n, const char*, const unsigned char* d, int l) { ((Files*)c)->save(n, d, l); }

// ---- 音声 ----
static void audioCb(ma_device* d, void* out, const void*, ma_uint32 n) {
    float* o = (float*)out; static float L[1024], R[1024]; (void)d;
    while (n) { int m = (int)(n < 1024 ? n : 1024); core->process(L, R, m); for (int i = 0; i < m; i++) { *o++ = L[i]; *o++ = R[i]; } n -= (ma_uint32)m; } }

// ---- MIDI ----
#ifdef _WIN32
static std::vector<HMIDIIN> ins; static HMIDIOUT hout = nullptr; static std::mutex outMu; static int inSel = -1; static UINT inCount = 0;
static void CALLBACK midiCb(HMIDIIN, UINT m, DWORD_PTR, DWORD_PTR p1, DWORD_PTR) { if (m == MIM_DATA) { unsigned char b[3] = {(unsigned char)p1, (unsigned char)(p1 >> 8), (unsigned char)(p1 >> 16)}; std::lock_guard<std::mutex> l(midiMu); app->gotMidi(b, 3); } }
static void openIns() { for (HMIDIIN h : ins) { midiInStop(h); midiInClose(h); } ins.clear(); inCount = midiInGetNumDevs(); for (UINT i = 0; i < inCount; i++) if (inSel < 0 || inSel == (int)i) { HMIDIIN h; if (midiInOpen(&h, i, (DWORD_PTR)midiCb, 0, CALLBACK_FUNCTION) == MMSYSERR_NOERROR) { midiInStart(h); ins.push_back(h); } } }
static int mCount(void*, bool out) { return (int)(out ? midiOutGetNumDevs() : midiInGetNumDevs()); }
static void mName(void*, bool out, int i, char* b, int n) { std::string s; if (out) { MIDIOUTCAPSW c; if (midiOutGetDevCapsW((UINT)i, &c, sizeof c) == MMSYSERR_NOERROR) s = utf8(c.szPname); } else { MIDIINCAPSW c; if (midiInGetDevCapsW((UINT)i, &c, sizeof c) == MMSYSERR_NOERROR) s = utf8(c.szPname); } snprintf(b, (size_t)n, "%s", s.c_str()); }
static void mSelect(void*, bool out, int i) { if (out) { std::lock_guard<std::mutex> l(outMu); if (hout) { midiOutReset(hout); midiOutClose(hout); hout = nullptr; } if (i >= 0 && midiOutOpen(&hout, (UINT)i, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) { hout = nullptr; app->midiOut = 0; app->toast("MIDI出力を開けませんでした"); } } else { inSel = i; openIns(); } }
static bool midiSend(const OutMsg& m) { std::lock_guard<std::mutex> l(outMu); if (hout) midiOutShortMsg(hout, (DWORD)(m.st | m.d1 << 8 | m.d2 << 16)); return true; }
static void midiHotplug() { if (midiInGetNumDevs() != inCount) openIns(); }
static std::vector<std::string> inNames() { std::vector<std::string> v; char b[128]; for (int i = 0; i < mCount(nullptr, false); i++) { mName(nullptr, false, i, b, sizeof b); v.push_back(b); } return v; }
static bool midiOutOn() { return hout != nullptr; }
static void midiStart() { openIns(); } static void midiPoll() {} static void midiStop() { mSelect(nullptr, true, -1); for (HMIDIIN h : ins) { midiInStop(h); midiInClose(h); } ins.clear(); }
#elif defined(__APPLE__)
#include "midi_apple.h"
#else
struct Port { int c, p; std::string name; };
static snd_seq_t* seq = nullptr; static int pin = -1, pout = -1, inSel = -1, outSel = -1; static Port curOut{-1, -1, ""}; static std::mutex seqMu; static unsigned lastHash = 0;
static std::vector<Port> ports(bool out) { std::vector<Port> v; if (!seq) return v; std::lock_guard<std::mutex> l(seqMu); snd_seq_client_info_t* ci; snd_seq_port_info_t* pi; snd_seq_client_info_alloca(&ci); snd_seq_port_info_alloca(&pi); snd_seq_client_info_set_client(ci, -1); unsigned need = out ? SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE : SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ; while (snd_seq_query_next_client(seq, ci) >= 0) { int c = snd_seq_client_info_get_client(ci); if (c == 0 || c == snd_seq_client_id(seq)) continue; snd_seq_port_info_set_client(pi, c); snd_seq_port_info_set_port(pi, -1); while (snd_seq_query_next_port(seq, pi) >= 0) if ((snd_seq_port_info_get_capability(pi) & need) == need) v.push_back({c, snd_seq_port_info_get_port(pi), snd_seq_port_info_get_name(pi)}); } return v; }
static void openIns() { auto v = ports(false); for (size_t i = 0; i < v.size(); i++) { bool on = inSel < 0 ? v[i].name.find("Midi Through") == std::string::npos : inSel == (int)i; std::lock_guard<std::mutex> l(seqMu); if (on) snd_seq_connect_from(seq, pin, v[i].c, v[i].p); else snd_seq_disconnect_from(seq, pin, v[i].c, v[i].p); } }
static int mCount(void*, bool out) { return (int)ports(out).size(); }
static void mName(void*, bool out, int i, char* b, int n) { auto v = ports(out); snprintf(b, (size_t)n, "%s", i < (int)v.size() ? v[(size_t)i].name.c_str() : ""); }
static void mSelect(void*, bool out, int i) { if (!seq) return; if (!out) { inSel = i; openIns(); return; } auto v = ports(true); std::lock_guard<std::mutex> l(seqMu); if (curOut.c >= 0) snd_seq_disconnect_to(seq, pout, curOut.c, curOut.p); curOut.c = -1; if (i >= 0 && i < (int)v.size() && snd_seq_connect_to(seq, pout, v[(size_t)i].c, v[(size_t)i].p) >= 0) curOut = v[(size_t)i]; }
static bool midiSend(const OutMsg& m) { if (!seq) return false; std::lock_guard<std::mutex> l(seqMu); snd_seq_event_t e; snd_seq_ev_clear(&e); snd_seq_ev_set_source(&e, pout); snd_seq_ev_set_subs(&e); snd_seq_ev_set_direct(&e); int c = m.st & 15, h = m.st & 0xF0; if (h == 0x90) snd_seq_ev_set_noteon(&e, c, m.d1, m.d2); else if (h == 0x80) snd_seq_ev_set_noteoff(&e, c, m.d1, m.d2); else if (h == 0xB0) snd_seq_ev_set_controller(&e, c, m.d1, m.d2); else if (h == 0xE0) snd_seq_ev_set_pitchbend(&e, c, (m.d2 << 7 | m.d1) - 8192); else return true; snd_seq_event_output_direct(seq, &e); return true; }
static std::vector<std::string> inNames() { std::vector<std::string> v; for (auto& p : ports(false)) if (p.name.find("Midi Through") == std::string::npos) v.push_back(p.name); return v; }
static bool midiOutOn() { return seq != nullptr; }   // 仮想ポートは常に出しておく
static void midiHotplug() { unsigned h = 0; for (auto& p : ports(false)) h = h * 31 + (unsigned)(p.c * 100 + p.p + 1); if (h != lastHash) { lastHash = h; if (inSel < 0) openIns(); } }
static void midiStart() { if (snd_seq_open(&seq, "default", SND_SEQ_OPEN_DUPLEX, SND_SEQ_NONBLOCK) < 0) { seq = nullptr; return; } snd_seq_set_client_name(seq, "Sitar"); pin = snd_seq_create_simple_port(seq, "入力", SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE, SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION | SND_SEQ_PORT_TYPE_SYNTHESIZER); pout = snd_seq_create_simple_port(seq, "出力", SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ, SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION); }
static void midiPoll() { if (!seq) return; for (int k = 0; k < 256; k++) { unsigned char b[3]; int n = 0; { std::lock_guard<std::mutex> l(seqMu); snd_seq_event_t* e; if (snd_seq_event_input(seq, &e) < 0 || !e) return; auto c = (unsigned char)e->data.note.channel; switch (e->type) { case SND_SEQ_EVENT_NOTEON: b[0] = 0x90 | c; b[1] = e->data.note.note; b[2] = e->data.note.velocity; n = 3; break; case SND_SEQ_EVENT_NOTEOFF: b[0] = 0x80 | c; b[1] = e->data.note.note; b[2] = 0; n = 3; break; case SND_SEQ_EVENT_CONTROLLER: b[0] = 0xB0 | (e->data.control.channel & 15); b[1] = e->data.control.param & 127; b[2] = e->data.control.value & 127; n = 3; break; case SND_SEQ_EVENT_PITCHBEND: { int v = e->data.control.value + 8192; b[0] = 0xE0 | (e->data.control.channel & 15); b[1] = v & 127; b[2] = (v >> 7) & 127; n = 3; break; } case SND_SEQ_EVENT_CLOCK: b[0] = 0xF8; n = 1; break; case SND_SEQ_EVENT_START: b[0] = 0xFA; n = 1; break; case SND_SEQ_EVENT_CONTINUE: b[0] = 0xFB; n = 1; break; case SND_SEQ_EVENT_STOP: b[0] = 0xFC; n = 1; break; default: break; } } if (n) app->gotMidi(b, n); } }
static void midiStop() { if (seq) snd_seq_close(seq); seq = nullptr; }
#endif

// 機器のつなぎ外しを画面に知らせる
static void deviceNews() { static std::vector<std::string> old; static bool first = true; auto v = inNames(); if (v == old) { first = false; return; } char b[160]; if (!first) { for (auto& s : v) if (std::count(old.begin(), old.end(), s) < std::count(v.begin(), v.end(), s)) { snprintf(b, sizeof b, "MIDI機器「%.90s」をつなぎました", s.c_str()); app->toast(b); } for (auto& s : old) if (std::count(old.begin(), old.end(), s) > std::count(v.begin(), v.end(), s)) { snprintf(b, sizeof b, "MIDI機器「%.90s」が外れました", s.c_str()); app->toast(b); } } first = false; old = v; }

// ---- OSC (UDP) ----
static std::atomic<int> netDirty{1};
static void netCfg(void*) { netDirty = 1; }
static void localIp(void*, char* b, int n) {
    static char ip[64] = ""; static double last = -1e9; double t = nowMs(); if (t - last > 5000) { last = t; ip[0] = 0;
#ifdef _WIN32
        char hn[256]; if (!gethostname(hn, sizeof hn)) { addrinfo hi, *r = nullptr; memset(&hi, 0, sizeof hi); hi.ai_family = AF_INET; if (!getaddrinfo(hn, nullptr, &hi, &r)) { for (addrinfo* q = r; q; q = q->ai_next) { const char* s = inet_ntoa(((sockaddr_in*)q->ai_addr)->sin_addr); if (strncmp(s, "127.", 4)) { snprintf(ip, sizeof ip, "%s", s); break; } } freeaddrinfo(r); } }
#else
        ifaddrs* a = nullptr; if (!getifaddrs(&a)) { for (ifaddrs* q = a; q; q = q->ifa_next) if (q->ifa_addr && q->ifa_addr->sa_family == AF_INET && !(q->ifa_flags & IFF_LOOPBACK) && (q->ifa_flags & IFF_UP)) { snprintf(ip, sizeof ip, "%s", inet_ntoa(((sockaddr_in*)q->ifa_addr)->sin_addr)); break; } freeifaddrs(a); }
#endif
    } snprintf(b, (size_t)n, "%s", ip); }
static void ioThread() {
    Sock in = BADSOCK, out = socket(AF_INET, SOCK_DGRAM, 0); sockaddr_in to; memset(&to, 0, sizeof to); bool snd = false;
    while (!quit) {
        if (netDirty.exchange(0)) { if (in != BADSOCK) { closesocket(in); in = BADSOCK; } if (app->oscIn) { in = socket(AF_INET, SOCK_DGRAM, 0); sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((unsigned short)app->portIn); a.sin_addr.s_addr = htonl(INADDR_ANY); if (bind(in, (sockaddr*)&a, sizeof a) != 0) { closesocket(in); in = BADSOCK; snprintf(app->lastMsg, sizeof app->lastMsg, "ポート %d は他のソフトが使用中です", app->portIn); app->dirty = true; } }
            to.sin_family = AF_INET; to.sin_port = htons((unsigned short)app->portOut); unsigned long ad = inet_addr(app->ip); to.sin_addr.s_addr = (unsigned)ad; snd = app->oscOut && ad != INADDR_NONE; }
        core->sendOut = snd || midiOutOn(); midiPoll(); OutMsg m; while (core->out.pop(m)) { midiSend(m); if (snd) { unsigned char b[64]; int n = App::oscOutMsg(m, b); if (n) sendto(out, (const char*)b, n, 0, (sockaddr*)&to, sizeof to); } }
        bool got = false; if (in != BADSOCK) { fd_set f; FD_ZERO(&f); FD_SET(in, &f); timeval tv = {0, 2000}; if (select((int)in + 1, &f, nullptr, nullptr, &tv) > 0) { char b[4096]; int n = (int)recv(in, b, sizeof b, 0); if (n > 0) { app->oscIn_((const unsigned char*)b, n); got = true; } } } else std::this_thread::sleep_for(std::chrono::milliseconds(2)); (void)got; }
    if (in != BADSOCK) closesocket(in); closesocket(out); }

static std::string cfgPath() {
#ifdef _WIN32
    wchar_t p[MAX_PATH]; if (SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, p) != S_OK) return ""; std::wstring d = std::wstring(p) + L"\\SitarOngen"; CreateDirectoryW(d.c_str(), nullptr); return utf8(d.c_str()) + "\\state.bin";
#elif defined(__APPLE__)
    const char* h = getenv("HOME"); std::string d = std::string(h ? h : ".") + "/Library/Application Support"; mkdir(d.c_str(), 0755); d += "/Sitar"; mkdir(d.c_str(), 0755); return d + "/state.bin";
#else
    const char* x = getenv("XDG_CONFIG_HOME"); const char* h = getenv("HOME"); std::string d = x && *x ? x : std::string(h ? h : ".") + "/.config"; mkdir(d.c_str(), 0755); d += "/sitar-ongen"; mkdir(d.c_str(), 0755); return d + "/state.bin";
#endif
}
static ma_device dev; static bool audioOk = false; static std::thread ioTh;
static bool openAudio() { ma_device_config c = ma_device_config_init(ma_device_type_playback); c.playback.format = ma_format_f32; c.playback.channels = 2; c.sampleRate = 0; c.periodSizeInMilliseconds = 6; c.periods = 2; c.dataCallback = audioCb; c.performanceProfile = ma_performance_profile_low_latency;
    ma_context* cx = nullptr;
#if ST_IOS
    static ma_context ctx; static bool made = false; if (!made) { ma_context_config cc = ma_context_config_init(); cc.coreaudio.sessionCategory = ma_ios_session_category_playback; cc.coreaudio.sessionCategoryOptions = ma_ios_session_category_option_mix_with_others; made = ma_context_init(nullptr, 0, &cc, &ctx) == MA_SUCCESS; } if (made) cx = &ctx;
#endif
    if (ma_device_init(cx, &c, &dev) != MA_SUCCESS) return false; core->e.prepare((float)dev.sampleRate); if (ma_device_start(&dev) != MA_SUCCESS) { ma_device_uninit(&dev); return false; } return true; }
static void saveCfg() { Vec<unsigned char> o; app->saveState(o); std::string cp = cfgPath(); if (!cp.empty()) writeAll(cp, o.d, (size_t)o.n); }
static void startApp() {
    core = new Core; core->followHost = false; Plat p; p.ctx = &files; p.openFile = Files::cOpen; p.saveFile = Files::cSave; p.midiCount = mCount; p.midiName = mName; p.midiSelect = mSelect; p.netConfig = netCfg; p.localIp = localIp; p.nowMs = nowMs; app = new App(core, p); files.app = app;
#if ST_IOS
    app->pl.android = true;   // 指で操作する画面
#endif
    std::vector<unsigned char> stv; if (readAll(cfgPath(), stv, 256u << 20)) app->loadState(stv.data(), (int)stv.size()); core->followHost = false;
    audioOk = openAudio(); app->now = nowMs(); if (!audioOk) app->toast("音声の出力先が見つかりません");
    midiStart(); ioTh = std::thread(ioThread); }
static void stopApp(bool save) { app->stopRec(); quit = true; if (ioTh.joinable()) ioTh.join(); if (audioOk) ma_device_uninit(&dev); audioOk = false; midiStop(); if (save) saveCfg(); }
#ifdef __APPLE__
#if ST_IOS
static void restartAudio() { if (audioOk && ma_device_get_state(&dev) == ma_device_state_started) return; if (audioOk) { ma_device_uninit(&dev); audioOk = false; } audioOk = openAudio(); }
static void openUrl(NSURL* u);
#include "app_ios.h"
#else
#include "app_mac.h"
#endif
#else
static int runApp(const std::string& arg) {
    startApp(); View v; v.app = app; v.files = &files; if (!arg.empty()) files.openPath(arg); int rc = 0;
#ifdef _WIN32
    HDC dc = GetDC(nullptr); float k = GetDeviceCaps(dc, LOGPIXELSX) / 96.f; ReleaseDC(nullptr, dc); v.onTick = [](void*) { static double l = 0; double t = nowMs(); if (t - l > 1500) { l = t; midiHotplug(); deviceNews(); } }; v.onClose = [] { PostQuitMessage(0); };
    if (v.create(nullptr, (int)(1100 * k), (int)(580 * k), L"Sitar")) { MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } } else rc = 1;
#else
    if (v.create(0, 1100, 580, "Sitar")) { double l = 0; while (!v.closed) { double t = nowMs(); if (t - l > 1500) { l = t; midiHotplug(); deviceNews(); } v.frame(); int w = (int)(16 - (nowMs() - t)); pollfd f = {v.fd(), POLLIN, 0}; if (w > 0) poll(&f, 1, w); } v.destroy(); } else { fprintf(stderr, "画面を開けません (X11 が必要です)\n"); rc = 1; }
#endif
    stopApp(rc == 0); return rc; }
#endif
#if ST_IOS
int main(int c, char** v) { @autoreleasepool { return UIApplicationMain(c, v, nil, NSStringFromClass([AppDelegate class])); } }
#elif defined(__APPLE__)
int main(int, char**) { return macMain(); }
#elif defined(_WIN32)
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) { SetProcessDPIAware(); WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); int n = 0; wchar_t** a = CommandLineToArgvW(GetCommandLineW(), &n); return runApp(n > 1 ? utf8(a[1]) : ""); }
#else
int main(int c, char** v) { XInitThreads(); return runApp(c > 1 ? v[1] : ""); }
#endif
