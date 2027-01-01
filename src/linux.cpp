// The Linux side: X11, looked up at run time, inside the host's window.
#include <dlfcn.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "pluginterfaces/gui/iplugview.h"
#include "platform.h"
using namespace Steinberg;

static std::string folder(bool make) {
    if (const char* t = getenv("D11_SOUNDS")) return t; const char* c = getenv("XDG_CONFIG_HOME"); const char* h = getenv("HOME"); std::string p = c && *c ? c : std::string(h ? h : "") + "/.config"; if (make) mkdir(p.c_str(), 0755); std::string old = p + "/DD11 Synth"; p += "/D11";
    if (access(p.c_str(), F_OK) && rename(old.c_str(), p.c_str()) && !access(old.c_str(), F_OK)) p = old;      // up to 1.1 it was called DD11 Synth
    if (make) mkdir(p.c_str(), 0755); return p;
}
FILE* openFile(const char* name, bool write) { return fopen((folder(write) + "/" + name + (write ? ".new" : "")).c_str(), write ? "w" : "r"); }
void keepFile(const char* name) { std::string p = folder(true) + "/" + name; rename((p + ".new").c_str(), p.c_str()); }

typedef void Display; typedef unsigned long XID;
struct KeyEvent { int type; unsigned long serial; int sent; Display* d; XID window, root, sub; unsigned long time; int x, y, xr, yr; unsigned state, code; int same; };      // key, button and motion events begin alike
union Event_ { int type; KeyEvent k; long pad[24]; };
static void* find(const char* n) { static void* l = dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL); return l ? dlsym(l, n) : nullptr; }
#define SYS(name, ret, ...) static ret (*name)(__VA_ARGS__) = (ret(*)(__VA_ARGS__))find(#name)
static Display* shown = nullptr;      // for the names of the keys
std::string keyName(int code) { SYS(XkbKeycodeToKeysym, unsigned long, Display*, unsigned char, int, int); if (!shown || !XkbKeycodeToKeysym || code > 0xFF) return ""; unsigned long c = XkbKeycodeToKeysym(shown, (unsigned char)(code + 8), 0, 0); if (c >= 'a' && c <= 'z') c -= 32; return c > 32 && c < 127 ? std::string(1, (char)c) : ""; }

struct XWindow_ : Window, Linux::ITimerHandler, Linux::IEventHandler {
    Canvas& C; Display* d = nullptr; XID win = 0; void* gc = nullptr; int w, h; Linux::IRunLoop* loop = nullptr; std::vector<uint32_t> big; bool focus = false;
    tresult PLUGIN_API queryInterface(const TUID id, void** o) override { if (FUnknownPrivate::iidEqual(id, Linux::IEventHandler_iid)) *o = static_cast<Linux::IEventHandler*>(this); else if (FUnknownPrivate::iidEqual(id, Linux::ITimerHandler_iid) || FUnknownPrivate::iidEqual(id, FUnknown_iid)) *o = static_cast<Linux::ITimerHandler*>(this); else { *o = nullptr; return kNoInterface; } return kResultOk; }
    uint32 PLUGIN_API addRef() override { return 2; } uint32 PLUGIN_API release() override { return 1; }      // lives as long as the screen, not as long as the host's pointers
    XWindow_(XID parent, int w_, int h_, Canvas& c, FUnknown* frame) : C(c), w(w_), h(h_) {
        SYS(XOpenDisplay, Display*, const char*); SYS(XCreateSimpleWindow, XID, Display*, XID, int, int, unsigned, unsigned, unsigned, unsigned long, unsigned long); SYS(XSelectInput, int, Display*, XID, long); SYS(XMapWindow, int, Display*, XID); SYS(XCreateGC, void*, Display*, XID, unsigned long, void*); SYS(XFlush, int, Display*); SYS(XConnectionNumber, int, Display*); SYS(XkbSetDetectableAutoRepeat, int, Display*, int, int*);
        if (!frame || frame->queryInterface(Linux::IRunLoop_iid, (void**)&loop) != kResultOk || !loop || !XOpenDisplay || !(d = XOpenDisplay(nullptr))) return;
        shown = d; win = XCreateSimpleWindow(d, parent, 0, 0, w, h, 0, 0, 0); XSelectInput(d, win, 1 | 2 | 4 | 8 | 64 | 1L << 15 | 1L << 21); gc = XCreateGC(d, win, 0, nullptr); if (XkbSetDetectableAutoRepeat) XkbSetDetectableAutoRepeat(d, 1, nullptr); XMapWindow(d, win); XFlush(d);      // keys, buttons, motion, exposure, focus
        loop->registerTimer(static_cast<Linux::ITimerHandler*>(this), 33); loop->registerEventHandler(static_cast<Linux::IEventHandler*>(this), XConnectionNumber(d));
    }
    ~XWindow_() {
        SYS(XDestroyWindow, int, Display*, XID); SYS(XFreeGC, int, Display*, void*); SYS(XCloseDisplay, int, Display*);
        if (win) { loop->unregisterTimer(static_cast<Linux::ITimerHandler*>(this)); loop->unregisterEventHandler(static_cast<Linux::IEventHandler*>(this)); XFreeGC(d, gc); XDestroyWindow(d, win); } if (loop) loop->release(); if (d) { if (shown == d) shown = nullptr; XCloseDisplay(d); }
    }
    void* handle() override { return (void*)win; }
    void resize(int a, int b) override { SYS(XResizeWindow, int, Display*, XID, unsigned, unsigned); w = std::max(1, a); h = std::max(1, b); if (win) XResizeWindow(d, win, w, h); }
    void PLUGIN_API onTimer() override { events(); paint(C.tick()); }
    void PLUGIN_API onFDIsSet(Linux::FileDescriptor) override { events(); }
    void paint(const uint32_t* p) {
        SYS(XDefaultScreen, int, Display*); SYS(XDefaultVisual, void*, Display*, int); SYS(XDefaultDepth, int, Display*, int); SYS(XCreateImage, void*, Display*, void*, unsigned, int, int, char*, unsigned, unsigned, int, int); SYS(XPutImage, int, Display*, XID, void*, void*, int, int, int, int, unsigned, unsigned); SYS(XFree, int, void*); SYS(XFlush, int, Display*);
        big.resize((size_t)w * h); for (int y = 0; y < h; y++) { const uint32_t* q = p + y * Canvas::H / h * Canvas::W; for (int x = 0; x < w; x++) big[(size_t)y * w + x] = q[x * Canvas::W / w]; }
        int s = XDefaultScreen(d); void* im = XCreateImage(d, XDefaultVisual(d, s), XDefaultDepth(d, s), 2, 0, (char*)big.data(), w, h, 32, 0); if (im) { XPutImage(d, win, gc, im, 0, 0, 0, 0, w, h); XFree(im); } XFlush(d);
    }
    void events() {
        SYS(XPending, int, Display*); SYS(XNextEvent, int, Display*, Event_*); SYS(XSetInputFocus, int, Display*, XID, int, unsigned long); Event_ e;
        while (XPending(d)) {
            XNextEvent(d, &e); if (e.type < 2 || e.type > 10) continue; int x = e.k.x * Canvas::W / w, y = e.k.y * Canvas::H / h;
            if (e.type == 2 || e.type == 3) { int s = (int)e.k.code - 8; s = s == 105 ? 0x14B : s == 106 ? 0x14D : s; std::string q = e.type == 2 && (e.k.state & 12) == 4 ? keyName(s) : ""; if (q == "Z" || q == "Y") C.undo(q == "Y" || e.k.state & 1); else if (e.type == 3 || !(e.k.state & 4)) C.key(s, e.type == 2); }      // Linux counts its keys like a PC, eight further on
            else if (e.type == 4) { if (e.k.code == 4 || e.k.code == 5) C.wheel(x, y, e.k.code == 4 ? 1 : -1); else if (e.k.code == 1 || e.k.code == 3) { XSetInputFocus(d, win, 2, 0); C.mouse(e.k.code, x, y); } }
            else if (e.type == 5) { if (e.k.code == 1) C.mouse(2, x, y); } else if (e.type == 6) C.mouse(0, x, y); else if (e.type == 10) C.blur();
        }
    }
};
Window* openWindow(void* parent, int w, int h, Canvas& c, void* loop) { auto* v = new XWindow_((XID)parent, w, h, c, (FUnknown*)loop); if (v->win) return v; delete v; return nullptr; }
