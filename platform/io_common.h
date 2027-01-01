// ファイル・時刻・設定など、Windows / Linux 共通の小物
#pragma once
#include "../core/ui.h"
#include <string>
#include <vector>
#include <mutex>
#include <thread>
#include <atomic>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#else
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#endif
namespace st {
#ifdef _WIN32
inline std::wstring wide(const char* s) { int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0); std::wstring w((size_t)n, 0); MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], n); w.resize((size_t)(n ? n - 1 : 0)); return w; }
inline std::string utf8(const wchar_t* s) { int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, nullptr, 0, nullptr, nullptr); std::string w((size_t)n, 0); WideCharToMultiByte(CP_UTF8, 0, s, -1, &w[0], n, nullptr, nullptr); w.resize((size_t)(n ? n - 1 : 0)); return w; }
inline double nowMs() { static LARGE_INTEGER f; if (!f.QuadPart) QueryPerformanceFrequency(&f); LARGE_INTEGER c; QueryPerformanceCounter(&c); return c.QuadPart * 1000.0 / f.QuadPart; }
inline FILE* fopen8(const std::string& p, const wchar_t* m) { return _wfopen(wide(p.c_str()).c_str(), m); }
#define ST_RB L"rb"
#define ST_WB L"wb"
#else
inline double nowMs() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
inline FILE* fopen8(const std::string& p, const char* m) { return fopen(p.c_str(), m); }
#define ST_RB "rb"
#define ST_WB "wb"
#endif
inline bool readAll(const std::string& p, std::vector<unsigned char>& o, size_t lim = 32u << 20) { FILE* f = fopen8(p, ST_RB); if (!f) return false; o.clear(); unsigned char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) { o.insert(o.end(), b, b + n); if (o.size() > lim) break; } fclose(f); return o.size() <= lim; }
inline bool writeAll(const std::string& p, const unsigned char* d, size_t n) { FILE* f = fopen8(p, ST_WB); if (!f) return false; bool ok = fwrite(d, 1, n, f) == n; ok = fclose(f) == 0 && ok; return ok; }
inline std::string safeName(const char* s) { std::string r; for (; *s; s++) r += strchr("\\/:*?\"<>|", *s) || (unsigned char)*s < 32 ? '_' : *s; return r.empty() ? "sitar" : r; }

// ファイル選択。Linux は zenity / kdialog を別スレッドで呼び、結果は poll() で受け取る
struct Files {
    App* app = nullptr; void* owner = nullptr; std::mutex mu; bool dragging = false, busy = false, doneOpen = false, doneSave = false; std::string path, name, note; std::vector<unsigned char> data; std::thread th;
    ~Files() { if (th.joinable()) th.join(); }
    void openPath(const std::string& p) { std::vector<unsigned char> d; if (!readAll(p, d)) app->toast("ファイルを読めませんでした"); else app->fileOpened(d.data(), (int)d.size(), p.c_str()); }
    void saved(const std::string& p, bool ok) { char b[320]; size_t k = p.find_last_of("/\\"); snprintf(b, sizeof b, ok ? "「%.80s」に保存しました" : "「%.80s」に保存できませんでした", p.c_str() + (k == std::string::npos ? 0 : k + 1)); app->toast(b); }
#ifdef _WIN32
    void open() { wchar_t f[2048] = L""; OPENFILENAMEW o; memset(&o, 0, sizeof o); o.lStructSize = sizeof o; o.hwndOwner = (HWND)owner; o.lpstrFilter = L"MIDI (*.mid;*.midi)\0*.mid;*.midi;*.smf;*.kar\0すべて\0*.*\0"; o.lpstrFile = f; o.nMaxFile = 2048; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER; if (GetOpenFileNameW(&o)) openPath(utf8(f)); }
    void save(const char* nm, const unsigned char* d, int n) { bool wav = strstr(nm, ".wav") != nullptr; std::wstring w = wide(safeName(nm).c_str()); wchar_t f[2048] = L""; wcsncpy(f, w.c_str(), 1000); OPENFILENAMEW o; memset(&o, 0, sizeof o); o.lStructSize = sizeof o; o.hwndOwner = (HWND)owner; o.lpstrFilter = wav ? L"WAV (*.wav)\0*.wav\0" : L"MIDI (*.mid)\0*.mid\0"; o.lpstrDefExt = wav ? L"wav" : L"mid"; o.lpstrFile = f; o.nMaxFile = 2048; o.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_EXPLORER; if (GetSaveFileNameW(&o)) { std::string p = utf8(f); saved(p, writeAll(p, d, (size_t)n)); } }
    void poll() {}
#elif defined(__APPLE__)
    void open(); void save(const char* nm, const unsigned char* d, int n); void poll() {}   // files_apple.h
#else
    static std::string sh(const std::string& s) { std::string r = "'"; for (char c : s) { if (c == '\'') r += "'\\''"; else r += c; } return r + "'"; }
    static bool have(const char* c) { const char* p = getenv("PATH"); std::string s = p ? p : "/usr/bin"; size_t i = 0; while (i <= s.size()) { size_t j = s.find(':', i); if (j == std::string::npos) j = s.size(); if (access((s.substr(i, j - i) + "/" + c).c_str(), X_OK) == 0) return true; i = j + 1; } return false; }
    static std::string ask(const std::string& cmd) { std::string r; FILE* p = popen(cmd.c_str(), "r"); if (!p) return r; char b[1024]; while (fgets(b, sizeof b, p)) r += b; pclose(p); while (!r.empty() && r.back() == '\n') r.pop_back(); return r; }
    void start(std::string cmd, bool op) { if (th.joinable()) th.join(); busy = true; th = std::thread([this, cmd, op] { std::string r = ask(cmd); std::lock_guard<std::mutex> l(mu); path = r; (op ? doneOpen : doneSave) = true; }); }
    void open() { if (busy) return; if (have("zenity")) start("zenity --file-selection --title='MIDIを開く' --file-filter='MIDI | *.mid *.midi *.MID *.smf *.kar' --file-filter='すべて | *' 2>/dev/null", true); else if (have("kdialog")) start("kdialog --getopenfilename ~ '*.mid *.midi' 2>/dev/null", true); else app->toast("ファイル選択には zenity か kdialog を入れてください"); }
    void save(const char* nm, const unsigned char* d, int n) {
        if (busy) return; data.assign(d, d + n); std::string s = safeName(nm); const char* h = getenv("HOME"); std::string dir = h ? h : ".";
        if (have("zenity")) start("zenity --file-selection --save --confirm-overwrite --title='保存' --filename=" + sh(dir + "/" + s) + " 2>/dev/null", false); else if (have("kdialog")) start("kdialog --getsavefilename " + sh(dir + "/" + s) + " 2>/dev/null", false); else { std::string p = dir + "/" + s; saved(p, writeAll(p, data.data(), data.size())); } }
    void poll() { std::string p; bool o, s; { std::lock_guard<std::mutex> l(mu); o = doneOpen; s = doneSave; if (!o && !s) return; doneOpen = doneSave = busy = false; p = path; } if (!p.empty()) { if (o) openPath(p); else saved(p, writeAll(p, data.data(), data.size())); } std::vector<unsigned char>().swap(data); }
#endif
    static void cOpen(void* c); static void cSave(void* c, const char* n, const char*, const unsigned char* d, int l);
};
} // namespace st
