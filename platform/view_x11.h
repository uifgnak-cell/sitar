#pragma once
#include "io_common.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/XKBlib.h>
#include <X11/Xresource.h>
#include <X11/keysym.h>
#include <X11/Xatom.h>
namespace st {
struct View {
    App* app = nullptr; Display* dp = nullptr; Window wnd = 0; GC gc = 0; int w = 0, h = 0; std::vector<Col> px; XImage* im = nullptr; bool child = false, need = true, closed = false, held = false; Atom del = 0; Files* files = nullptr;
    static float dpiScale(Display* d) { char* s = XResourceManagerString(d); float r = 1; if (s) { char* p = strstr(s, "Xft.dpi:"); if (p) r = (float)atof(p + 8) / 96; } return clampv(r, 1.f, 3.f); }
    bool create(unsigned long parent, int W, int H, const char* title) {
        dp = XOpenDisplay(nullptr); if (!dp) return false; int sc = DefaultScreen(dp); child = parent != 0; if (!child) { float k = dpiScale(dp); W = (int)(W * k); H = (int)(H * k); W = tmin(W, DisplayWidth(dp, sc)); H = tmin(H, DisplayHeight(dp, sc)); }
        XVisualInfo vi; if (!XMatchVisualInfo(dp, sc, 24, TrueColor, &vi)) { XCloseDisplay(dp); dp = nullptr; return false; }
        XSetWindowAttributes a; memset(&a, 0, sizeof a); a.colormap = XCreateColormap(dp, RootWindow(dp, sc), vi.visual, AllocNone); a.event_mask = ExposureMask | StructureNotifyMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | FocusChangeMask | (child ? 0 : KeyPressMask | KeyReleaseMask);
        w = W; h = H; wnd = XCreateWindow(dp, child ? parent : RootWindow(dp, sc), 0, 0, (unsigned)w, (unsigned)h, 0, 24, InputOutput, vi.visual, CWColormap | CWEventMask | CWBorderPixel, &a); vis = vi.visual;
        if (!child) { XStoreName(dp, wnd, title); Atom u = XInternAtom(dp, "UTF8_STRING", False); XChangeProperty(dp, wnd, XInternAtom(dp, "_NET_WM_NAME", False), u, 8, PropModeReplace, (const unsigned char*)title, (int)strlen(title)); del = XInternAtom(dp, "WM_DELETE_WINDOW", False); XSetWMProtocols(dp, wnd, &del, 1); XSizeHints sh; memset(&sh, 0, sizeof sh); sh.flags = PMinSize; sh.min_width = 780; sh.min_height = 400; XSetWMNormalHints(dp, wnd, &sh); char cn[] = "sitar-ongen"; XClassHint ch = {cn, cn}; XSetClassHint(dp, wnd, &ch); XkbSetDetectableAutoRepeat(dp, True, nullptr); }
        gc = XCreateGC(dp, wnd, 0, nullptr); XMapWindow(dp, wnd); XFlush(dp); return true; }
    Visual* vis = nullptr;
    int fd() const { return dp ? ConnectionNumber(dp) : -1; }
    void events() { if (!dp) return; while (XPending(dp)) { XEvent e; XNextEvent(dp, &e); switch (e.type) {
        case Expose: need = true; break; case ConfigureNotify: if (e.xconfigure.width != w || e.xconfigure.height != h) { w = e.xconfigure.width; h = e.xconfigure.height; need = true; } break;
        case ButtonPress: { float x = (float)e.xbutton.x, y = (float)e.xbutton.y; if (e.xbutton.button == 1) app->down(0, x, y); else if (e.xbutton.button == 3) app->rightClick(x, y); else if (e.xbutton.button == 4) app->wheel(x, y, 1); else if (e.xbutton.button == 5) app->wheel(x, y, -1); break; }
        case ButtonRelease: if (e.xbutton.button == 1) app->up(0); break;
        case MotionNotify: { while (XCheckTypedWindowEvent(dp, wnd, MotionNotify, &e)) {} app->hover((float)e.xmotion.x, (float)e.xmotion.y); app->moveTo(0, (float)e.xmotion.x, (float)e.xmotion.y); break; }
        case KeyPress: case KeyRelease: { KeySym k = XkbKeycodeToKeysym(dp, (KeyCode)e.xkey.keycode, 0, 0); if (e.type == KeyPress) { char tb[8] = ""; KeySym ks; XLookupString(&e.xkey, tb, sizeof tb, &ks, nullptr); int tc = ks == XK_Delete ? 8 : (unsigned char)tb[0]; if (app->typing(tc)) break; } if (e.type == KeyPress) { bool ct = e.xkey.state & ControlMask; int q = k == XK_Delete || k == XK_BackSpace ? 0 : ct && k == 'z' ? 1 : ct && k == 'y' ? 2 : ct && k == 'a' ? 3 : -1; if (q >= 0) { app->editKey(q); break; } } int c = k >= 'a' && k <= 'z' ? (int)(k - 32) : k < 128 ? (int)k : 0; if (c && !(e.xkey.state & (ControlMask | Mod1Mask) && e.type == KeyPress)) app->key(c, e.type == KeyPress); break; }
        case FocusOut: for (int i = 0; i < 256; i++) if (app->keyHeld[i]) app->key(i, false); break;
        case ClientMessage: if ((Atom)e.xclient.data.l[0] == del) closed = true; break; } } }
    void frame() { if (!dp) return; events(); if (files) files->poll(); if (app->tick()) need = true; if (!need || w < 8 || h < 8) return; need = false;
        if (!im || im->width != w || im->height != h) { if (im) { im->data = nullptr; XDestroyImage(im); } px.resize((size_t)w * h); im = XCreateImage(dp, vis, 24, ZPixmap, 0, (char*)px.data(), (unsigned)w, (unsigned)h, 32, w * 4); if (!im) return; }
        app->draw(px.data(), w, h, w); XPutImage(dp, wnd, gc, im, 0, 0, 0, 0, (unsigned)w, (unsigned)h); XFlush(dp); }
    void resize(int W, int H) { if (dp && (W != w || H != h)) { w = W; h = H; XResizeWindow(dp, wnd, (unsigned)W, (unsigned)H); need = true; XFlush(dp); } }
    void destroy() { if (!dp) return; app->up(0); if (im) { im->data = nullptr; XDestroyImage(im); im = nullptr; } XFreeGC(dp, gc); XDestroyWindow(dp, wnd); XCloseDisplay(dp); dp = nullptr; }
};
} // namespace st
