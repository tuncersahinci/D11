// A tiny silent host: loads the plugin like a music program does, plays every preset through it, and clicks its screen in a window that is never shown.
// host.exe <DD11.vst3 dll> <out.f32> <folder for pictures>
#include <windows.h>
#include <fstream>
#include <string>
#include "pluginterfaces/base/keycodes.h"
#include <cstdio>
#include <vector>
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "../src/engine.h"
#include "../src/presets.h"
using namespace Steinberg; using namespace Steinberg::Vst;
#define NOREF tresult PLUGIN_API queryInterface(const TUID, void** o) override { *o = nullptr; return kNoInterface; } uint32 PLUGIN_API addRef() override { return 1; } uint32 PLUGIN_API release() override { return 1; }
static int bad = 0; static void check(bool ok, const char* what) { printf("%s  %s\n", ok ? "ok " : "BAD", what); bad += !ok; }
struct Events : IEventList { NOREF std::vector<Event> v; int32 PLUGIN_API getEventCount() override { return (int32)v.size(); } tresult PLUGIN_API getEvent(int32 i, Event& e) override { e = v[i]; return kResultOk; } tresult PLUGIN_API addEvent(Event& e) override { v.push_back(e); return kResultOk; } };
struct Queue : IParamValueQueue { NOREF ParamID id; double val; ParamID PLUGIN_API getParameterId() override { return id; } int32 PLUGIN_API getPointCount() override { return 1; } tresult PLUGIN_API getPoint(int32, int32& o, ParamValue& v) override { o = 0; v = val; return kResultOk; } tresult PLUGIN_API addPoint(int32, ParamValue, int32&) override { return kResultFalse; } };
struct Changes : IParameterChanges { NOREF std::vector<Queue> v; int32 PLUGIN_API getParameterCount() override { return (int32)v.size(); } IParamValueQueue* PLUGIN_API getParameterData(int32 i) override { return &v[i]; } IParamValueQueue* PLUGIN_API addParameterData(const ParamID&, int32&) override { return nullptr; } };
struct Handler : IComponentHandler { NOREF Changes* to; int open = 0, edits = 0; IEditController* c; tresult PLUGIN_API beginEdit(ParamID) override { open++; return kResultOk; } tresult PLUGIN_API performEdit(ParamID i, ParamValue v) override { edits++; Queue q; q.id = i; q.val = v; to->v.push_back(q); return kResultOk; } tresult PLUGIN_API endEdit(ParamID) override { open--; return kResultOk; } tresult PLUGIN_API restartComponent(int32) override { return kResultOk; } };
struct Mem : IBStream { NOREF std::vector<char> d; size_t at = 0; tresult PLUGIN_API read(void* b, int32 n, int32* g) override { n = (int32)std::min((size_t)n, d.size() - at); memcpy(b, d.data() + at, n); at += n; if (g) *g = n; return kResultOk; } tresult PLUGIN_API write(void* b, int32 n, int32* g) override { d.insert(d.end(), (char*)b, (char*)b + n); if (g) *g = n; return kResultOk; } tresult PLUGIN_API seek(int64, int32, int64*) override { return kResultFalse; } tresult PLUGIN_API tell(int64*) override { return kResultFalse; } };
static IAudioProcessor* proc; static Changes changes; static float L[512], R[512];
static float block(Events& e, int n = 512, double bpm = 120) {
    float* ch[2] = {L, R}; AudioBusBuffers o; o.numChannels = 2; o.channelBuffers32 = ch; ProcessContext c = {}; c.state = ProcessContext::kTempoValid; c.tempo = bpm;
    ProcessData d; d.processMode = kOffline; d.symbolicSampleSize = kSample32; d.numSamples = n; d.numInputs = 0; d.numOutputs = 1; d.outputs = &o; d.inputEvents = &e; Changes now = changes; changes.v.clear(); d.inputParameterChanges = &now; d.processContext = &c;
    proc->process(d); float m = 0; for (int i = 0; i < n; i++) m = std::max(m, std::fabs(L[i])); return m;
}
static Event ev(int n, int at, bool on) { Event e = {}; e.sampleOffset = at; e.type = on ? Event::kNoteOnEvent : Event::kNoteOffEvent; if (on) e.noteOn.pitch = (int16)n, e.noteOn.velocity = 1, e.noteOn.noteId = -1; else e.noteOff.pitch = (int16)n, e.noteOff.noteId = -1; return e; }
int main(int, char** a) {
    setvbuf(stdout, nullptr, _IONBF, 0); HMODULE m = LoadLibraryA(a[1]); check(m, "the plugin loads"); if (!m) { printf("error %lu\n", GetLastError()); return 1; }
    ((bool(PLUGIN_API*)())GetProcAddress(m, "InitDll"))(); auto* f = ((IPluginFactory * (PLUGIN_API*)()) GetProcAddress(m, "GetPluginFactory"))();
    PClassInfo ci; f->getClassInfo(0, &ci); IComponent* comp = nullptr; f->createInstance(ci.cid, IComponent_iid, (void**)&comp); check(comp, ci.name); comp->initialize(nullptr);
    IEditController* ctl = nullptr; comp->queryInterface(IAudioProcessor_iid, (void**)&proc); comp->queryInterface(IEditController_iid, (void**)&ctl); check(proc && ctl, "it has sound and settings");
    Handler h; h.to = &changes; h.c = ctl; ctl->setComponentHandler(&h);
    ProcessSetup s; s.processMode = kOffline; s.symbolicSampleSize = kSample32; s.maxSamplesPerBlock = 512; s.sampleRate = 44100; check(proc->setupProcessing(s) == kResultOk, "44100 Hz");
    FILE* out = fopen(a[2], "wb"); const int drums[4] = {36, 38, 42, 49}; bool both = true, wrong = false;
    for (int i = 0; i < N_PRESETS; i++) {      // the same notes as render.cpp, in blocks of 512
        ctl->setParamNormalized(P_PRESET, i / (N_PRESETS - 1.)); ctl->setParamNormalized(P_EREP, 0); comp->setActive(true); proc->setProcessing(true); bool dr = PRESETS[i].v[0] == 2; wrong |= std::lround(ctl->normalizedParamToPlain(P_PRESET, ctl->getParamNormalized(P_PRESET))) != i;
        for (int n = 0; n < 44100; n += 512) { int len = std::min(512, 44100 - n); Events e; for (int k = 0; k < 4; k++) { int t = k * 11025; if (t >= n && t < n + len) { if (dr) e.v.push_back(ev(drums[k], t - n, true)); else if (!k) e.v.push_back(ev(60, 0, true)); else if (k == 2) e.v.push_back(ev(60, t - n, false)); } } block(e, len); fwrite(L, 4, len, out); both &= !memcmp(L, R, len * 4); }
        proc->setProcessing(false); comp->setActive(false);
    }
    fclose(out); check(both, "left and right are the same"); check(!wrong, "every preset can be chosen from the host");
    comp->setActive(true); proc->setProcessing(true); Events none;

    // ---- the project is saved and opened again ----
    ctl->setParamNormalized(P_PRESET, 30 / (N_PRESETS - 1.)); ctl->setParamNormalized(P_DECA, .77); ctl->setParamNormalized(P_ETIME, .4); Mem st; comp->getState(&st); std::vector<double> was; for (int i = 0; i < P_COUNT; i++) was.push_back(ctl->getParamNormalized(i));
    ctl->setParamNormalized(P_PRESET, 0); comp->setState(&st); bool same = true; for (int i = 0; i < P_COUNT; i++) same &= std::fabs(ctl->getParamNormalized(i) - was[i]) < 1e-6; check(same, "a saved project comes back the same");
    Mem junk; junk.d.assign(50, 'x'); check(comp->setState(&junk) != kResultOk, "a broken project is refused");

    // ---- its echo follows the tempo ----
    ctl->setParamNormalized(P_PRESET, 0); ctl->setParamNormalized(P_ETIME, toNorm(P_ETIME, 1)); ctl->setParamNormalized(P_EREP, toNorm(P_EREP, 60)); ctl->setParamNormalized(P_REL, 0);
    for (double bpm : {120., 90.}) { comp->setActive(true); int want = (int)(60 / bpm * 44100), first = -1; for (int n = 0; n < 60000; n += 512) { Events e; if (!n) e.v = {ev(60, 0, true), ev(60, 400, false)}; block(e, 512, bpm); for (int i = 0; i < 512 && first < 0; i++) if (n + i > 6000 && std::fabs(L[i]) > 1e-5) first = n + i; } char t[80]; snprintf(t, 80, "echo at %.0f BPM after %d samples, wanted %d", bpm, first, want); check(first >= want && first < want + 60, t); }

    // ---- the screen, in a window that is never shown ----
    HWND top = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, "STATIC", "", WS_POPUP, 0, 0, 960, 540, nullptr, nullptr, GetModuleHandle(nullptr), nullptr); IPlugView* v = ctl->createView(ViewType::kEditor); check(v && v->attached(top, kPlatformTypeHWND) == kResultOk, "the screen opens"); HWND w = GetWindow(top, GW_CHILD);
    HDC sc = GetDC(nullptr), dc = CreateCompatibleDC(sc); BITMAPINFO bi = {}; bi.bmiHeader = {sizeof(BITMAPINFOHEADER), 960, -540, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; void* bits; SelectObject(dc, CreateDIBSection(dc, &bi, 0, &bits, nullptr, 0)); int shots = 0;
    auto tick = [&] { SendMessageA(w, WM_TIMER, 1, 0); }; auto shot = [&] { tick(); SendMessageA(w, WM_PRINTCLIENT, (WPARAM)dc, 0); GdiFlush(); char n[300]; snprintf(n, 300, "%s/shot%02d.raw", a[3], shots++); FILE* q = fopen(n, "wb"); fwrite(bits, 4, 960 * 540, q); fclose(q); };
    auto P = [](int x, int y) { return MAKELPARAM(x * 2 + 1, y * 2 + 1); }; auto down = [&](int x, int y) { SendMessageA(w, WM_LBUTTONDOWN, 1, P(x, y)); }; auto up = [&](int x, int y) { SendMessageA(w, WM_LBUTTONUP, 0, P(x, y)); }; auto click = [&](int x, int y) { down(x, y); up(x, y); };
    auto preset = [&] { return (int)std::lround(ctl->normalizedParamToPlain(P_PRESET, ctl->getParamNormalized(P_PRESET))); }; auto plain = [&](int i) { return ctl->normalizedParamToPlain(i, ctl->getParamNormalized(i)); };
    ctl->setParamNormalized(P_PRESET, 1. / (N_PRESETS - 1)); ctl->setParamNormalized(P_PRESET, 0); tick(); shot();
    click(368, 17); check(preset() == 1, "the right arrow takes the next sound"); click(160, 17); click(160, 17); check(preset() == N_PRESETS - 1, "the left arrow goes round to the last"); shot();
    for (int g = 1; g < 8; g++) { click(40, 45 + g * 18); click(150, 45); check(PRESETS[preset()].tab == g && (preset() == 0 || PRESETS[preset() - 1].tab == g - 1), TABS[g]); block(none); down(151, 240); up(151, 240); down(200, 250); for (int i = 0; i < 9; i++) block(none); shot(); up(200, 250); block(none); }
    click(40, 45); click(150, 45); block(none); down(18 + 14 * 7, 255); float loud = block(none); block(none); check(loud > .001f, "clicking a key makes a sound"); shot(); up(18 + 14 * 7, 255); for (int i = 0; i < 100; i++) block(none);
    down(310, 107); SendMessageA(w, WM_MOUSEMOVE, 1, P(340, 107)); shot(); double dec = plain(P_DECA); up(340, 107); check(dec > 500, "dragging DECAY changes it"); check(h.open == 0 && h.edits > 0, "every change is told to the host and finished"); block(none); check(std::fabs(plain(P_DECA) - dec) < .5, "the host's echo of it changes nothing");
    click(169, 193); shot(); double mine = plain(P_DECA); click(40, 45); click(150, 63); check(std::fabs(plain(P_DECA) - mine) > 1, "another sound"); click(40, 45 + 8 * 18); click(150, 45); check(std::fabs(plain(P_DECA) - mine) < 1, "SAVE IT keeps my own sound"); block(none);
    v->removed(); v->release(); v = ctl->createView(ViewType::kEditor); v->attached(top, kPlatformTypeHWND); w = GetWindow(top, GW_CHILD); click(40, 45); click(150, 63); click(40, 45 + 8 * 18); click(150, 45); check(std::fabs(plain(P_DECA) - mine) < 1, "it is still there when the screen is opened again");
    // ---- the computer keyboard ----
    auto key = [&](int code, bool on) { SendMessageA(w, on ? WM_KEYDOWN : WM_KEYUP, 0, (LPARAM)code << 16); }; auto quietDown = [&] { for (int i = 0; i < 400; i++) block(none); }; auto right = [&](int x, int y) { SendMessageA(w, WM_RBUTTONDOWN, 2, P(x, y)); }; auto pressed = [&](int code) { quietDown(); key(code, true); block(none); float m = block(none); key(code, false); block(none); return m > .001f; };
    click(40, 45); click(150, 63); check(!pressed(0x2C), "TYPE off: typing plays nothing"); click(30, 17); shot(); quietDown(); key(0x2C, true); key(0x2C, true); key(0x10, true); for (int i = 0; i < 4; i++) block(none); shot(); key(0x10, false); block(none); float still = block(none); key(0x2C, false); quietDown(); float gone = block(none);
    check(still > .001f && gone < 1e-4f, "TYPE on: two keys play two notes, and each stops by itself"); check(!pressed(0x39), "the space bar is left to the host");
    right(18 + 14 * 7, 255); shot(); key(0x39, true); key(0x39, false); check(pressed(0x39), "right-click a note, press a key: now that key plays it"); check(!pressed(0x2C), "and the old key no longer does");
    v->removed(); v->release(); v = ctl->createView(ViewType::kEditor); v->attached(top, kPlatformTypeHWND); w = GetWindow(top, GW_CHILD); click(30, 17); check(pressed(0x39), "my keys are still there when the screen is opened again"); right(30, 17); check(pressed(0x2C) && !pressed(0x39), "right-click TYPE brings the usual keys back"); quietDown();
    key(0x2C, true); block(none); SendMessageA(w, WM_KILLFOCUS, 0, 0); quietDown(); check(block(none) < 1e-4f, "no note hangs when the keyboard goes elsewhere"); click(30, 17); click(40, 45 + 8 * 18); click(150, 45);
    // ---- the octave changer ----
    click(40, 45); click(150, 63); auto pitch = [&] { block(none); int n = 0; float last = 0; for (int i = 0; i < 20; i++) { block(none); for (int k = 0; k < 512; k++) { float x = L[k]; if (last <= 0 && x > 0) n++; if (x) last = x; } } return n; };
    auto clicked = [&] { quietDown(); down(18 + 14 * 7, 255); int n = pitch(); up(18 + 14 * 7, 255); quietDown(); return n; }; int mid = clicked(); click(134, 17); shot(); int high = clicked(); click(102, 17); int back = clicked(); click(68, 17); int deep = clicked();
    printf("     crossings: %d, up %d, back %d, down %d\n", mid, high, back, deep); check(std::abs(high - 2 * mid) <= 3 && back == mid && std::abs(2 * deep - mid) <= 3, "+ plays an octave higher, - an octave lower, the number goes back to 0"); for (int i = 0; i < 9; i++) click(68, 17); shot(); check(clicked() > 0, "the lowest octave still plays"); click(102, 17);
    click(30, 17); quietDown(); key(0x2C, true); int t0 = pitch(); key(0x2C, false); key(0x14D, true); quietDown(); key(0x2C, true); int t1 = pitch(); key(0x14B, true); key(0x2C, false); quietDown(); check(std::abs(t1 - 2 * t0) <= 3, "the right arrow moves the typing an octave up"); check(block(none) < 1e-4f, "changing octave with a key held leaves no note hanging"); click(30, 17); click(40, 45 + 8 * 18); click(150, 45);
    // ---- undo ----
    auto combo = [&](int c, bool shift = false) { BYTE k[256] = {}; k[VK_CONTROL] = 0x80; if (shift) k[VK_SHIFT] = 0x80; SetKeyboardState(k); SendMessageA(w, WM_KEYDOWN, c, 0x2C << 16); memset(k, 0, sizeof k); SetKeyboardState(k); block(none); };
    auto near_ = [&](int id, double v) { return std::fabs(plain(id) - v) < .5; }; auto spin = [&](int x, int y, int d) { POINT q = {x * 2 + 1, y * 2 + 1}; ClientToScreen(w, &q); SendMessageA(w, WM_MOUSEWHEEL, MAKEWPARAM(0, d * 120), MAKELPARAM(q.x, q.y)); block(none); };
    click(40, 45); click(150, 63); block(none); for (int i = 0; i < 25; i++) tick(); int e0 = h.edits; double d0 = plain(P_DECA), s0 = plain(P_SUSA); down(310, 107); for (int x = 311; x < 341; x++) SendMessageA(w, WM_MOUSEMOVE, 1, P(x, 107)); up(340, 107); block(none); double d1 = plain(P_DECA); down(310, 121); SendMessageA(w, WM_MOUSEMOVE, 1, P(345, 121)); up(345, 121); block(none); double s1 = plain(P_SUSA);
    e0 = h.edits; combo('Z'); check(near_(P_SUSA, s0) && near_(P_DECA, d1) && !near_(P_DECA, d0), "Ctrl+Z takes back the last setting only"); check(h.edits == e0 + 1 && h.open == 0, "and the host is told"); shot(); combo('Z'); check(near_(P_DECA, d0) && preset() == 1, "once more: the whole drag before it, in one step");
    combo('Y'); check(near_(P_DECA, d1), "Ctrl+Y brings it back"); combo('Z', true); check(near_(P_SUSA, s1), "and Ctrl+Shift+Z the next"); combo('Z'); combo('Z'); down(310, 107); up(310, 107); block(none); double d2 = plain(P_DECA); combo('Y'); check(near_(P_DECA, d2), "after something new there is nothing to bring back"); combo('Z');
    click(150, 81); block(none); combo('Z'); check(preset() == 1 && near_(P_DECA, d0), "choosing a sound"); for (int i = 0; i < 25; i++) tick(); for (int i = 0; i < 5; i++) spin(310, 107, 1); double d3 = plain(P_DECA); combo('Z'); check(d3 > d0 + 1 && near_(P_DECA, d0), "five turns of the wheel are one step");
    auto lines = [&] { char n[MAX_PATH]; GetEnvironmentVariableA("DD11_SOUNDS", n, MAX_PATH); std::ifstream f(std::string(n) + "/my sounds.txt"); int c = 0; std::string l; while (std::getline(f, l)) c++; return c; }; int had = lines(); click(169, 193); bool saved = lines() == had + 1; combo('Z'); check(saved && lines() == had && preset() == 1, "saving my own sound"); combo('Y'); check(lines() == had + 1, "and back");
    click(222, 45); click(222, 45); bool gone1 = lines() == had; combo('Z'); check(gone1 && lines() == had + 1, "removing my own sound"); shot();
    click(30, 17); right(18 + 14 * 7, 255); key(0x39, true); key(0x39, false); bool had39 = pressed(0x39); combo('Z'); check(had39 && !pressed(0x39) && pressed(0x2C), "a changed key"); quietDown(); shot(); click(30, 17);
    click(40, 45); click(150, 63); down(310, 107); SendMessageA(w, WM_MOUSEMOVE, 1, P(330, 107)); double mid1 = plain(P_DECA); combo('Z'); check(near_(P_DECA, mid1), "nothing happens in the middle of a drag"); up(330, 107); block(none);
    check(v->onKeyDown('z', 0, kCommandKey) == kResultTrue && near_(P_DECA, d0), "a host that keeps the keyboard can pass Ctrl+Z on"); v->removed(); v->release(); v = ctl->createView(ViewType::kEditor); v->attached(top, kPlatformTypeHWND); w = GetWindow(top, GW_CHILD); combo('Y'); check(near_(P_DECA, mid1), "it still works after closing and opening the screen");
    Mem pj; comp->getState(&pj); pj.at = 0; comp->setState(&pj); tick(); double d4 = plain(P_DECA); check(v->onKeyDown('z', 0, kCommandKey) == kResultFalse && near_(P_DECA, d4), "loading a project clears it, and then Ctrl+Z is the host's");
    for (int i = 0; i < 130; i++) { click(150, i % 2 ? 63 : 81); block(none); } int steps = 0; while (v->onKeyDown('z', 0, kCommandKey) == kResultTrue && steps < 200) steps++; check(steps == 100, "a hundred steps are kept"); check(h.open == 0, "every change was finished"); click(40, 45 + 8 * 18); click(150, 45);
    click(222, 45); shot(); click(222, 45); shot(); ViewRect r(0, 0, 1500, 700); v->checkSizeConstraint(&r); check(r.getWidth() == 1440 && r.getHeight() == 810, "it grows in whole steps"); 
    v->removed(); v->release(); DestroyWindow(top);
    proc->setProcessing(false); comp->setActive(false); comp->terminate(); ctl->release(); proc->release(); uint32 left = comp->release(); check(left == 0, "nothing is left behind"); ((bool(PLUGIN_API*)())GetProcAddress(m, "ExitDll"))(); FreeLibrary(m); printf("%d problems\n", bad); return bad;
}
