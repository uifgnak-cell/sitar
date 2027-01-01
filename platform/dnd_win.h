// Windows のドラッグ＆ドロップ (OLE)。MIDI ファイルを DAW の画面とやり取りする
#pragma once
#include "io_common.h"
#include <ole2.h>
namespace st {
// 受け取り: DAW の中の画面に .mid を落とせるようにする
struct DropIn : IDropTarget {
    LONG ref = 1; Files* files; bool ok = false; explicit DropIn(Files* f) : files(f) {}
    static bool can(IDataObject* d) { FORMATETC f = {CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL}; return d && d->QueryGetData(&f) == S_OK; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r, void** o) override { if (IsEqualIID(r, IID_IUnknown) || IsEqualIID(r, IID_IDropTarget)) { *o = this; AddRef(); return S_OK; } *o = nullptr; return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return (ULONG)InterlockedIncrement(&ref); }
    ULONG STDMETHODCALLTYPE Release() override { LONG n = InterlockedDecrement(&ref); if (!n) delete this; return (ULONG)n; }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* d, DWORD, POINTL, DWORD* e) override { ok = can(d); *e = ok ? DROPEFFECT_COPY : DROPEFFECT_NONE; return S_OK; }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL, DWORD* e) override { *e = ok ? DROPEFFECT_COPY : DROPEFFECT_NONE; return S_OK; }
    HRESULT STDMETHODCALLTYPE DragLeave() override { ok = false; return S_OK; }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* d, DWORD, POINTL, DWORD* e) override { *e = DROPEFFECT_NONE; FORMATETC f = {CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL}; STGMEDIUM m; if (!d || files->dragging || d->GetData(&f, &m) != S_OK) return S_OK; wchar_t p[2048]; if (DragQueryFileW((HDROP)m.hGlobal, 0, p, 2048)) { files->openPath(utf8(p)); *e = DROPEFFECT_COPY; } ReleaseStgMedium(&m); return S_OK; }
};
// 送り出し: ファイル 1 つ
struct DragData : IDataObject {
    LONG ref = 1; std::wstring path; explicit DragData(const std::wstring& p) : path(p) {}
    static FORMATETC fmt() { return FORMATETC{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL}; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r, void** o) override { if (IsEqualIID(r, IID_IUnknown) || IsEqualIID(r, IID_IDataObject)) { *o = this; AddRef(); return S_OK; } *o = nullptr; return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return (ULONG)InterlockedIncrement(&ref); }
    ULONG STDMETHODCALLTYPE Release() override { LONG n = InterlockedDecrement(&ref); if (!n) delete this; return (ULONG)n; }
    HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* f) override { return f->cfFormat == CF_HDROP && (f->tymed & TYMED_HGLOBAL) && f->dwAspect == DVASPECT_CONTENT ? S_OK : DV_E_FORMATETC; }
    HRESULT STDMETHODCALLTYPE GetData(FORMATETC* f, STGMEDIUM* m) override { if (QueryGetData(f) != S_OK) return DV_E_FORMATETC; size_t n = sizeof(DROPFILES) + (path.size() + 2) * sizeof(wchar_t); HGLOBAL h = GlobalAlloc(GHND, n); if (!h) return E_OUTOFMEMORY; DROPFILES* d = (DROPFILES*)GlobalLock(h); d->pFiles = sizeof(DROPFILES); d->fWide = TRUE; memcpy((char*)d + sizeof(DROPFILES), path.c_str(), path.size() * sizeof(wchar_t)); GlobalUnlock(h); m->tymed = TYMED_HGLOBAL; m->hGlobal = h; m->pUnkForRelease = nullptr; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC*, STGMEDIUM*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC*, FORMATETC* o) override { o->ptd = nullptr; return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetData(FORMATETC*, STGMEDIUM*, BOOL) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD dir, IEnumFORMATETC** e) override { if (dir != DATADIR_GET) return E_NOTIMPL; FORMATETC f = fmt(); return SHCreateStdEnumFmtEtc(1, &f, e); }
    HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*) override { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT STDMETHODCALLTYPE DUnadvise(DWORD) override { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA**) override { return OLE_E_ADVISENOTSUPPORTED; }
};
struct DragSrc : IDropSource {
    LONG ref = 1;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r, void** o) override { if (IsEqualIID(r, IID_IUnknown) || IsEqualIID(r, IID_IDropSource)) { *o = this; AddRef(); return S_OK; } *o = nullptr; return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return (ULONG)InterlockedIncrement(&ref); }
    ULONG STDMETHODCALLTYPE Release() override { LONG n = InterlockedDecrement(&ref); if (!n) delete this; return (ULONG)n; }
    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL esc, DWORD k) override { return esc ? DRAGDROP_S_CANCEL : k & MK_LBUTTON ? S_OK : DRAGDROP_S_DROP; }
    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }
};
inline bool dragOut(Files* fs, const char* name, const unsigned char* d, int n) {
    wchar_t t[MAX_PATH]; DWORD k = GetTempPathW(MAX_PATH, t); if (!k || k >= MAX_PATH) return false; std::wstring dir = std::wstring(t) + L"Sitar"; CreateDirectoryW(dir.c_str(), nullptr); std::wstring p = dir + L"\\" + wide(safeName(name).c_str()); if (!writeAll(utf8(p.c_str()), d, (size_t)n)) { fs->app->toast("MIDIファイルを用意できませんでした"); return false; }
    ReleaseCapture(); HRESULT ole = OleInitialize(nullptr); DragData* o = new DragData(p); DragSrc* s = new DragSrc; DWORD e = DROPEFFECT_NONE; fs->dragging = true; HRESULT r = DoDragDrop(o, s, DROPEFFECT_COPY, &e); fs->dragging = false; o->Release(); s->Release(); if (SUCCEEDED(ole)) OleUninitialize(); return r == DRAGDROP_S_DROP && e != DROPEFFECT_NONE; }
} // namespace st
