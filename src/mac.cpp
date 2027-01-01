// The Mac side, written against the system's libraries at run time, so it can be built anywhere without Apple's developer files.
#include <dlfcn.h>
#include <sys/stat.h>
#include <unistd.h>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include "platform.h"

typedef void* id; struct Point { double x, y; }; struct Rect { double x, y, w, h; };
static void* lib(const char* p) { return dlopen(p, RTLD_LAZY | RTLD_GLOBAL); }
static void* find(const char* n) {
    static bool ok = (lib("/usr/lib/libobjc.A.dylib"), lib("/System/Library/Frameworks/Cocoa.framework/Cocoa"), lib("/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics"), lib("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation"), lib("/System/Library/Frameworks/Carbon.framework/Carbon"), true); (void)ok;
    return dlsym(RTLD_DEFAULT, n);
}
#define SYS(name, ret, ...) static ret (*name)(__VA_ARGS__) = nullptr; if (!name) name = (ret(*)(__VA_ARGS__))find(#name)
static id sel(const char* n) { SYS(sel_registerName, id, const char*); return sel_registerName(n); }
static id cls(const char* n) { SYS(objc_getClass, id, const char*); return objc_getClass(n); }
template <class R = id, class... A> static R msg(id o, const char* s, A... a) { static void* f = find("objc_msgSend"); return ((R(*)(id, id, A...))f)(o, sel(s), a...); }
static Rect rectOf(id o, const char* s) {
#if defined(__x86_64__)
    static void* f = find("objc_msgSend_stret");
#else
    static void* f = find("objc_msgSend");
#endif
    return ((Rect(*)(id, id))f)(o, sel(s));
}
static id str(const char* s) { return msg(cls("NSString"), "stringWithUTF8String:", s); }

// ---- files and keys ----
static std::string folder(bool make) {
    if (const char* t = getenv("D11_SOUNDS")) return t; const char* h = getenv("HOME"); std::string d = std::string(h ? h : "") + "/Library/Application Support/", p = d + "D11", old = d + "DD11 Synth";
    if (access(p.c_str(), F_OK) && rename(old.c_str(), p.c_str()) && !access(old.c_str(), F_OK)) p = old;      // up to 1.1 it was called DD11 Synth
    if (make) mkdir(p.c_str(), 0755); return p;
}
FILE* openFile(const char* name, bool write) { return fopen((folder(write) + "/" + name + (write ? ".new" : "")).c_str(), write ? "w" : "r"); }
void keepFile(const char* name) { std::string p = folder(true) + "/" + name; rename((p + ".new").c_str(), p.c_str()); }
// Mac key numbers -> PC scan codes
static const short SCAN[128] = {0x1E, 0x1F, 0x20, 0x21, 0x23, 0x22, 0x2C, 0x2D, 0x2E, 0x2F, 0x56, 0x30, 0x10, 0x11, 0x12, 0x13, 0x15, 0x14, 2, 3, 4, 5, 7, 6, 0x0D, 0x0A, 8, 0x0C, 9, 0x0B, 0x1B, 0x18, 0x16, 0x1A, 0x17, 0x19, 0x1C, 0x26, 0x24, 0x28, 0x25, 0x27, 0x2B, 0x33, 0x35, 0x31, 0x32, 0x34, 0x0F, 0x39, 0x29, 0x0E, 0, 1};
static int scanOf(int k) { return k == 123 ? 0x14B : k == 124 ? 0x14D : k >= 0 && k < 128 ? SCAN[k] : 0; }
std::string keyName(int code) {      // asks the keyboard layout that is on
    int k = -1; for (int i = 0; i < 128; i++) if (SCAN[i] == code) { k = i; break; } if (k < 0) return "";
    SYS(TISCopyCurrentKeyboardLayoutInputSource, id, void); SYS(TISGetInputSourceProperty, id, id, id); SYS(CFDataGetBytePtr, const uint8_t*, id); SYS(LMGetKbdType, uint8_t, void); SYS(CFRelease, void, id);
    SYS(UCKeyTranslate, int32_t, const void*, uint16_t, uint16_t, uint32_t, uint32_t, uint32_t, uint32_t*, unsigned long, unsigned long*, uint16_t*); id* prop = (id*)find("kTISPropertyUnicodeKeyLayoutData"); unsigned c = 0;
    if (TISCopyCurrentKeyboardLayoutInputSource && TISGetInputSourceProperty && CFDataGetBytePtr && LMGetKbdType && UCKeyTranslate && prop) if (id src = TISCopyCurrentKeyboardLayoutInputSource()) {
        if (id data = TISGetInputSourceProperty(src, *prop)) { uint32_t dead = 0; unsigned long n = 0; uint16_t u[4] = {}; if (!UCKeyTranslate(CFDataGetBytePtr(data), (uint16_t)k, 3, 0, LMGetKbdType(), 1, &dead, 4, &n, u) && n) c = u[0]; } CFRelease(src);
    }
    if (c >= 'a' && c <= 'z') c -= 32; return c > 32 && c < 127 ? std::string(1, (char)c) : "";
}

// ---- the window ----
struct MacWindow; static MacWindow* of(id view);
struct MacWindow : Window {
    Canvas& C; id view = nullptr, timer = nullptr; const uint32_t* pic; double turned = 0;
    MacWindow(id parent, int w, int h, Canvas& c);
    ~MacWindow() { SYS(object_setInstanceVariable, id, id, const char*, void*); if (timer) msg<void>(timer, "invalidate"); if (view) { object_setInstanceVariable(view, "owner", nullptr); msg<void>(view, "removeFromSuperview"); msg<void>(view, "release"); } }
    void* handle() override { return view; }
    void resize(int w, int h) override { msg<void>(view, "setFrameSize:", Point{(double)w, (double)h}); msg<void>(view, "setNeedsDisplay:", true); }
    void draw() {
        SYS(CFDataCreate, id, id, const uint8_t*, long); SYS(CGDataProviderCreateWithCFData, id, id); SYS(CGColorSpaceCreateDeviceRGB, id, void); SYS(CGImageCreate, id, size_t, size_t, size_t, size_t, size_t, id, uint32_t, id, const double*, bool, int32_t);
        SYS(CGContextSetInterpolationQuality, void, id, int32_t); SYS(CGContextDrawImage, void, id, Rect, id); SYS(CGContextTranslateCTM, void, id, double, double); SYS(CGContextScaleCTM, void, id, double, double); SYS(CFRelease, void, id); SYS(CGContextSaveGState, void, id); SYS(CGContextRestoreGState, void, id);
        id ctx = msg(msg(cls("NSGraphicsContext"), "currentContext"), "CGContext"); if (!ctx) return; Rect b = rectOf(view, "bounds");
        id data = CFDataCreate(nullptr, (const uint8_t*)pic, Canvas::W * Canvas::H * 4), from = CGDataProviderCreateWithCFData(data), space = CGColorSpaceCreateDeviceRGB(), im = CGImageCreate(Canvas::W, Canvas::H, 8, 32, Canvas::W * 4, space, 6 | 2 << 12, from, nullptr, false, 0);      // no alpha, blue first
        CGContextSaveGState(ctx); CGContextSetInterpolationQuality(ctx, 1); CGContextTranslateCTM(ctx, 0, b.h); CGContextScaleCTM(ctx, 1, -1); CGContextDrawImage(ctx, Rect{0, 0, b.w, b.h}, im); CGContextRestoreGState(ctx); CFRelease(im); CFRelease(space); CFRelease(from); CFRelease(data);
    }
    void at(id ev, int& x, int& y) { Point p = msg<Point>(view, "convertPoint:fromView:", msg<Point>(ev, "locationInWindow"), (id) nullptr); Rect b = rectOf(view, "bounds"); x = (int)std::floor(p.x * Canvas::W / std::max(1., b.w)); y = (int)std::floor(p.y * Canvas::H / std::max(1., b.h)); }
    void mouse(int what, id ev) { int x, y; at(ev, x, y); if (what == 1 || what == 3) msg<bool>(msg(view, "window"), "makeFirstResponder:", view); if (what == 1 && msg<unsigned long>(ev, "modifierFlags") & 1 << 18) what = 3; C.mouse(what, x, y); }      // control-click is a right-click
};
static MacWindow* of(id view) { SYS(object_getInstanceVariable, id, id, const char*, void**); void* p = nullptr; object_getInstanceVariable(view, "owner", &p); return (MacWindow*)p; }
static bool yes(id, id) { return true; }
static void vDraw(id v, id, Rect) { if (auto* w = of(v)) w->draw(); }
static void vTick(id v, id, id) { if (auto* w = of(v)) { w->pic = w->C.tick(); msg<void>(v, "setNeedsDisplay:", true); } }
static void vDown(id v, id, id e) { if (auto* w = of(v)) w->mouse(1, e); }
static void vMove(id v, id, id e) { if (auto* w = of(v)) w->mouse(0, e); }
static void vUp(id v, id, id e) { if (auto* w = of(v)) w->mouse(2, e); }
static void vRight(id v, id, id e) { if (auto* w = of(v)) w->mouse(3, e); }
static void vWheel(id v, id, id e) {
    auto* w = of(v); if (!w) return; double d = msg<double>(e, "scrollingDeltaY"); if (msg<bool>(e, "hasPreciseScrollingDeltas")) d /= 12; else if (d) d = d > 0 ? 1 : -1;
    w->turned += d; int x, y; w->at(e, x, y); while (std::fabs(w->turned) >= 1) { int s = w->turned > 0 ? 1 : -1; w->turned -= s; w->C.wheel(x, y, s); }
}
static void vKey(id v, id, id e) { auto* w = of(v); bool cmd = msg<unsigned long>(e, "modifierFlags") & (1 << 20 | 1 << 18); if (w && !cmd && w->C.key(scanOf(msg<unsigned short>(e, "keyCode")), true)) return; if (id n = msg(v, "nextResponder")) msg<void>(n, "keyDown:", e); }
static void vKeyUp(id v, id, id e) { auto* w = of(v); if (w && w->C.key(scanOf(msg<unsigned short>(e, "keyCode")), false)) return; if (id n = msg(v, "nextResponder")) msg<void>(n, "keyUp:", e); }
static bool vCommand(id v, id, id e) {      // Cmd+Z and Ctrl+Z, with Shift or as Y: forward again
    auto* w = of(v); unsigned long f = msg<unsigned long>(e, "modifierFlags"); if (!w || !(f & (1 << 20 | 1 << 18)) || f & 1 << 19 || msg<unsigned long>(e, "type") != 10 || msg(msg(v, "window"), "firstResponder") != v) return false;
    id s = msg(e, "charactersIgnoringModifiers"); const char* c = s ? msg<const char*>(s, "UTF8String") : nullptr; int k = c ? c[0] | 32 : 0; return (k == 'z' || k == 'y') && c[1] == 0 && w->C.undo(k == 'y' || f & 1 << 17);
}
static bool vResign(id v, id) { if (auto* w = of(v)) w->C.blur(); return true; }
static id newClass(const char* name, const char* super) { SYS(objc_allocateClassPair, id, id, const char*, size_t); char n[64]; snprintf(n, sizeof n, "%s_%p", name, (void*)&of); return objc_allocateClassPair(cls(super), n, 0); }      // the address keeps two copies of us apart
template <class F> static void add(id c, const char* s, F f, const char* types) { SYS(class_addMethod, bool, id, id, void*, const char*); class_addMethod(c, sel(s), (void*)f, types); }
static void ready(id c) { SYS(objc_registerClassPair, void, id); objc_registerClassPair(c); }
#if defined(__x86_64__)
#define B_ "c"
#else
#define B_ "B"
#endif
static id viewClass() {
    static id c = nullptr; if (c) return c; SYS(class_addIvar, bool, id, const char*, size_t, uint8_t, const char*); c = newClass("D11View", "NSView"); class_addIvar(c, "owner", sizeof(void*), 3, "^v");
    for (const char* s : {"isFlipped", "isOpaque", "acceptsFirstResponder"}) add(c, s, yes, B_ "@:"); add(c, "acceptsFirstMouse:", +[](id, id, id) { return true; }, B_ "@:@"); add(c, "resignFirstResponder", vResign, B_ "@:");
    add(c, "drawRect:", vDraw, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}"); add(c, "d11Tick:", vTick, "v@:@"); add(c, "mouseDown:", vDown, "v@:@"); add(c, "mouseDragged:", vMove, "v@:@"); add(c, "mouseMoved:", vMove, "v@:@"); add(c, "mouseUp:", vUp, "v@:@"); add(c, "rightMouseDown:", vRight, "v@:@");
    add(c, "scrollWheel:", vWheel, "v@:@"); add(c, "keyDown:", vKey, "v@:@"); add(c, "keyUp:", vKeyUp, "v@:@"); add(c, "performKeyEquivalent:", vCommand, B_ "@:@"); ready(c); return c;
}
MacWindow::MacWindow(id parent, int w, int h, Canvas& c) : C(c), pic(c.tick()) {
    SYS(object_setInstanceVariable, id, id, const char*, void*); view = msg(msg(viewClass(), "alloc"), "initWithFrame:", Rect{0, 0, (double)w, (double)h}); object_setInstanceVariable(view, "owner", this); msg<void>(parent, "addSubview:", view);
    timer = msg(cls("NSTimer"), "timerWithTimeInterval:target:selector:userInfo:repeats:", 1 / 30., view, sel("d11Tick:"), (id) nullptr, true); msg<void>(msg(cls("NSRunLoop"), "currentRunLoop"), "addTimer:forMode:", timer, str("kCFRunLoopCommonModes"));
}
Window* openWindow(void* parent, int w, int h, Canvas& c, void*) { return find("objc_msgSend") && parent ? new MacWindow(parent, w, h, c) : nullptr; }

#ifdef D11_PROGRAM
// ---- sound ----
struct Desc { uint32_t type, sub, maker, flags, mask; }; struct Format { double rate; uint32_t id, flags, packet, frames, frame, channels, bits, zero; }; struct Buffers { uint32_t n; struct { uint32_t channels, size; void* data; } b[1]; };
static std::atomic<long long> frames{0};
static int32_t fill(void* p, uint32_t*, const void*, uint32_t, uint32_t n, Buffers* b) { ((Player*)p)->render((float*)b->b[0].data, (int)n, 44100); frames += n; return 0; }
struct Callback { int32_t (*f)(void*, uint32_t*, const void*, uint32_t, uint32_t, Buffers*); void* p; };
static id startSound(Player* p) {
    lib("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox"); lib("/System/Library/Frameworks/AudioUnit.framework/AudioUnit"); SYS(AudioComponentFindNext, id, id, const Desc*); SYS(AudioComponentInstanceNew, int32_t, id, id*); SYS(AudioUnitSetProperty, int32_t, id, uint32_t, uint32_t, uint32_t, const void*, uint32_t); SYS(AudioUnitInitialize, int32_t, id); SYS(AudioOutputUnitStart, int32_t, id);
    if (!AudioComponentFindNext || !AudioComponentInstanceNew || !AudioUnitSetProperty || !AudioUnitInitialize || !AudioOutputUnitStart) return nullptr;
    Desc d = {'auou', 'def ', 'appl', 0, 0}; id c = AudioComponentFindNext(nullptr, &d), u = nullptr; if (!c || AudioComponentInstanceNew(c, &u)) return nullptr;
    Format f = {44100, 'lpcm', 1 | 8, 8, 1, 8, 2, 32, 0}; Callback k = {fill, p}; if (AudioUnitSetProperty(u, 8, 1, 0, &f, sizeof f) || AudioUnitSetProperty(u, 23, 1, 0, &k, sizeof k) || AudioUnitInitialize(u) || AudioOutputUnitStart(u)) return nullptr; return u;
}
// ---- MIDI ----
#pragma pack(push, 4)
struct Packet { uint64_t time; uint16_t size; uint8_t data[256]; }; struct Packets { uint32_t n; Packet first; };
#pragma pack(pop)
static void midiIn(const Packets* l, void* p, void*) {
    const Packet* q = &l->first;
    for (uint32_t i = 0; i < l->n; i++) {
        int run = 0; for (int k = 0; k < q->size;) { int s = q->data[k]; if (s >= 0xF0) { k++; if (s == 0xF0) while (k < q->size && q->data[k] != 0xF7) k++; continue; } if (s & 0x80) { run = s; k++; } if (!run) { k++; continue; } int n = (run & 0xE0) == 0xC0 ? 1 : 2; if (k + n > q->size) break; ((Player*)p)->midi(run, q->data[k], n > 1 ? q->data[k + 1] : 0); k += n; }
        uintptr_t next = (uintptr_t)(q->data + q->size);
#if defined(__aarch64__)
        next = (next + 3) & ~(uintptr_t)3;
#endif
        q = (const Packet*)next;
    }
}
static unsigned long seen = 0;
static void openMidi(Player* p) {
    lib("/System/Library/Frameworks/CoreMIDI.framework/CoreMIDI"); SYS(MIDIClientCreate, int32_t, id, void*, void*, uint32_t*); SYS(MIDIInputPortCreate, int32_t, uint32_t, id, void (*)(const Packets*, void*, void*), void*, uint32_t*); SYS(MIDIGetNumberOfSources, unsigned long, void); SYS(MIDIGetSource, uint32_t, unsigned long); SYS(MIDIPortConnectSource, int32_t, uint32_t, uint32_t, void*); SYS(MIDIPortDispose, int32_t, uint32_t);
    if (!MIDIClientCreate || !MIDIInputPortCreate || !MIDIGetNumberOfSources || !MIDIGetSource || !MIDIPortConnectSource || !MIDIPortDispose) return; static uint32_t client = 0, port = 0; if (!client && MIDIClientCreate(str("D11"), nullptr, nullptr, &client)) { client = 0; return; }
    unsigned long n = MIDIGetNumberOfSources(); if (n == seen && port) return; if (port) MIDIPortDispose(port); port = 0; if (MIDIInputPortCreate(client, str("In"), midiIn, p, &port)) { port = 0; return; } for (unsigned long i = 0; i < n; i++) MIDIPortConnectSource(port, MIDIGetSource(i), nullptr); seen = n;
}
// ---- the program ----
static Player* player;
int runProgram(const char* title, Canvas& c, Player& p, bool test) {
    if (!find("objc_msgSend")) return 1; player = &p; id pool = msg(msg(cls("NSAutoreleasePool"), "alloc"), "init"), app = msg(cls("NSApplication"), "sharedApplication"); msg<bool>(app, "setActivationPolicy:", test ? 2L : 0L);
    Rect r = {0, 0, 2. * Canvas::W, 2. * Canvas::H}; id win = msg(msg(cls("NSWindow"), "alloc"), "initWithContentRect:styleMask:backing:defer:", r, 1UL | 2 | 4 | 8, 2UL, false); msg<void>(win, "setTitle:", str(title)); msg<void>(win, "setReleasedWhenClosed:", false);
    msg<void>(win, "setContentAspectRatio:", Point{16, 9}); msg<void>(win, "setContentMinSize:", Point{(double)Canvas::W, (double)Canvas::H}); msg<void>(win, "setAcceptsMouseMovedEvents:", true); MacWindow in(msg(win, "contentView"), 2 * Canvas::W, 2 * Canvas::H, c); msg<void>(in.view, "setAutoresizingMask:", 18UL);
    if (test) {
        float b[1024], m = 0; c.key(0x2C, true); for (int i = 0; i < 50; i++) { p.render(b, 512, 44100); for (float x : b) m = std::max(m, std::fabs(x)); } c.key(0x2C, false); for (int i = 0; i < 700; i++) p.render(b, 512, 44100);
        id img = msg(in.view, "bitmapImageRepForCachingDisplayInRect:", r); msg<void>(in.view, "cacheDisplayInRect:toBitmapImageRep:", r, img); unsigned long bytes = msg<unsigned long>(msg(img, "TIFFRepresentation"), "length"); id u = startSound(&p); usleep(700000); openMidi(&p);
        printf("typed %.4f, picture %lu bytes, sound device %s and took %lld samples, %lu MIDI devices, Z key says %s\n", m, bytes, u ? "opened" : "FAILED", (long long)frames, seen, keyName(0x2C).c_str()); msg<void>(pool, "drain"); return m > .01 && bytes > 1000 && frames > 0 ? 0 : 1;
    }
    id bar = msg(msg(cls("NSMenu"), "alloc"), "init"), item = msg(msg(cls("NSMenuItem"), "alloc"), "init"), menu = msg(msg(cls("NSMenu"), "alloc"), "init"); msg(menu, "addItemWithTitle:action:keyEquivalent:", str("Quit D11"), sel("terminate:"), str("q")); msg<void>(item, "setSubmenu:", menu); msg<void>(bar, "addItem:", item); msg<void>(app, "setMainMenu:", bar);
    id dc = newClass("D11App", "NSObject"); add(dc, "applicationShouldTerminateAfterLastWindowClosed:", +[](id, id, id) { return true; }, B_ "@:@"); add(dc, "look:", +[](id, id, id) { openMidi(player); }, "v@:@"); ready(dc); id del = msg(msg(dc, "alloc"), "init"); msg<void>(app, "setDelegate:", del);
    if (!startSound(&p)) { msg<void>(win, "setTitle:", str("D11 (no sound device found)")); } openMidi(&p); msg(cls("NSTimer"), "scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:", 2., del, sel("look:"), (id) nullptr, true);
    msg<void>(win, "center"); msg<void>(win, "makeKeyAndOrderFront:", (id) nullptr); msg<bool>(win, "makeFirstResponder:", in.view); msg<void>(app, "activateIgnoringOtherApps:", true); msg<void>(app, "run"); return 0;
}
#endif
