#pragma once
#include "io_common.h"
#include "dnd_win.h"
extern "C" IMAGE_DOS_HEADER __ImageBase;
namespace st {
struct View {
    App* app = nullptr; HWND wnd = nullptr; std::vector<Col> px; int w = 0, h = 0; void (*onTick)(void*) = nullptr; void* ud = nullptr; bool child = false, first = true; void (*onClose)() = nullptr; Files* files = nullptr; DropIn* din = nullptr; bool ole = false;
    static LRESULT CALLBACK proc(HWND hw, UINT m, WPARAM wp, LPARAM lp) {
        View* v = (View*)GetWindowLongPtrW(hw, GWLP_USERDATA);
        if (m == WM_NCCREATE) { SetWindowLongPtrW(hw, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)lp)->lpCreateParams); return DefWindowProcW(hw, m, wp, lp); }
        if (!v || !v->app) return DefWindowProcW(hw, m, wp, lp);
        switch (m) {
        case WM_TIMER: if (v->onTick) v->onTick(v->ud); if (v->app->tick()) InvalidateRect(hw, nullptr, FALSE); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_SIZE: InvalidateRect(hw, nullptr, FALSE); return 0;
        case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(hw, &ps); RECT r; GetClientRect(hw, &r); int w = r.right, h = r.bottom; if (w > 0 && h > 0) { v->px.resize((size_t)w * h); v->app->draw(v->px.data(), w, h, w); BITMAPINFO bi; memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER); bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; SetDIBitsToDevice(dc, 0, 0, (DWORD)w, (DWORD)h, 0, 0, 0, (UINT)h, v->px.data(), &bi, DIB_RGB_COLORS); } EndPaint(hw, &ps); return 0; }
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: SetCapture(hw); if (!v->child) SetFocus(hw); v->app->down(0, (float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp)); return 0;
        case WM_MOUSEMOVE: v->app->hover((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp)); v->app->moveTo(0, (float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp)); return 0;
        case WM_LBUTTONUP: v->app->up(0); ReleaseCapture(); return 0;
        case WM_CAPTURECHANGED: v->app->up(0); return 0;
        case WM_MOUSEWHEEL: { POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}; ScreenToClient(hw, &p); v->app->wheel((float)p.x, (float)p.y, GET_WHEEL_DELTA_WPARAM(wp) / 120.f); return 0; }
        case WM_RBUTTONDOWN: v->app->rightClick((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp)); return 0;
        case WM_KEYDOWN: case WM_KEYUP: if (!v->child && m == WM_KEYDOWN) { int k = (int)wp; k = k >= VK_NUMPAD0 && k <= VK_NUMPAD9 ? k - VK_NUMPAD0 + '0' : k == VK_DECIMAL || k == VK_OEM_PERIOD ? '.' : k == VK_DELETE ? 8 : k; if (v->app->typing(k)) return 0; } if (!v->child && m == WM_KEYDOWN) { bool ct = GetKeyState(VK_CONTROL) < 0; int k = wp == VK_DELETE || wp == VK_BACK ? 0 : ct && wp == 'Z' ? 1 : ct && wp == 'Y' ? 2 : ct && wp == 'A' ? 3 : -1; if (k >= 0) v->app->editKey(k); if (k >= 0 || ct) return 0; } if (!v->child && v->app->key((int)wp, m == WM_KEYDOWN)) return 0; break;
        case WM_KILLFOCUS: if (!v->child) for (int i = 0; i < 256; i++) if (v->app->keyHeld[i]) v->app->key(i, false); return 0;
        case WM_DROPFILES: { wchar_t f[2048]; if (DragQueryFileW((HDROP)wp, 0, f, 2048) && v->files) v->files->openPath(utf8(f)); DragFinish((HDROP)wp); return 0; }
        case WM_GETMINMAXINFO: if (!v->child) { ((MINMAXINFO*)lp)->ptMinTrackSize = POINT{820, 440}; return 0; } break;
        case WM_DESTROY: KillTimer(hw, 1); if (v->onClose) v->onClose(); return 0; }
        return DefWindowProcW(hw, m, wp, lp); }
    bool create(void* parent, int W, int H, const wchar_t* title) {
        HINSTANCE hi = (HINSTANCE)&__ImageBase; wchar_t cls[64]; swprintf(cls, 64, L"SitarOngenView%p", (void*)hi); WNDCLASSEXW wc; memset(&wc, 0, sizeof wc); wc.cbSize = sizeof wc; wc.style = CS_DBLCLKS; wc.lpfnWndProc = proc; wc.hInstance = hi; wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW); wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1)); wc.lpszClassName = cls; RegisterClassExW(&wc);
        child = parent != nullptr; RECT r = {0, 0, W, H}; DWORD stl = child ? WS_CHILD | WS_VISIBLE : WS_OVERLAPPEDWINDOW; if (!child) AdjustWindowRect(&r, stl, FALSE);
        wnd = CreateWindowExW(child ? 0 : WS_EX_ACCEPTFILES, cls, title, stl, child ? 0 : CW_USEDEFAULT, child ? 0 : CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, (HWND)parent, nullptr, hi, this); if (!wnd) return false; if (files) files->owner = wnd; if (child && files) { ole = SUCCEEDED(OleInitialize(nullptr)); din = new DropIn(files); if (RegisterDragDrop(wnd, din) != S_OK) { din->Release(); din = nullptr; } } SetTimer(wnd, 1, 16, nullptr); if (!child) ShowWindow(wnd, SW_SHOW); return true; }
    void resize(int W, int H) { if (wnd) SetWindowPos(wnd, nullptr, 0, 0, W, H, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); }
    void destroy() { if (wnd) { HWND k = wnd; wnd = nullptr; if (files) files->owner = nullptr; if (din) { RevokeDragDrop(k); din->Release(); din = nullptr; } DestroyWindow(k); if (ole) OleUninitialize(); ole = false; } }
};
} // namespace st
