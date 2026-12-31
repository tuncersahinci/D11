// The retro screen, 480x270 pixels, drawn by hand into memory. Knows nothing about Windows or VST3.
#pragma once
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include "engine.h"
#include "presets.h"

static const unsigned char FONT[] = {
#embed "font.bin"
};

struct Sound { std::string name; float v[25]; };

// What the screen, the sound and the host share.
struct Moment { float v[P_COUNT]; int preset; std::string ownName; std::vector<Sound> own; std::map<int, int> keymap; };      // everything Ctrl+Z can bring back
struct Change { Moment before, after; int wheel; };

struct Shared {
    std::vector<Change> past, future; int seen = 0; std::atomic<int> foreign{0};      // for undo, used by the screen only. foreign: counts when the host put other values in place
    std::atomic<int> octave{0};      // of the piano on the screen and of the typing
    std::atomic<float> p[P_COUNT]; std::atomic<int> preset{0}; std::atomic<bool> keys[128]; std::atomic<float> wave[4096]; std::atomic<unsigned> waveAt{0};      // wave: the last samples played
    Shared() { for (auto& k : keys) k = false; for (auto& x : wave) x = 0; load(0); }
    void load(int i) { if (i < 0 || i >= N_PRESETS) return; preset = i; p[P_PRESET] = (float)i; for (int k = 0; k < 25; k++) p[k + 1] = PRESETS[i].v[k]; }
};

struct Actions {      // what the screen asks for
    virtual void beginEdit(int id) = 0; virtual void edit(int id) = 0; virtual void endEdit(int id) = 0;      // the value is already in Shared
    virtual void loaded() = 0;                                  // all values changed
    virtual void note(int n, float vel, bool on) = 0;
    virtual void saveOwn(const std::vector<Sound>& s) = 0;
    virtual void saveKeys(const std::map<int, int>& k) = 0;
    virtual std::string keyName(int code) = 0;                  // what is printed on a key of the computer keyboard
};

// Keys are known by their place on the keyboard (PC scan codes), so every language gets the same shape: two rows of piano keys.
enum { KEY_ESC = 1, KEY_BACK = 14, KEY_LEFT = 0x14B, KEY_RIGHT = 0x14D };
inline std::map<int, int> defaultKeys() {
    std::map<int, int> m; const int low[] = {0x2C, 0x1F, 0x2D, 0x20, 0x2E, 0x2F, 0x22, 0x30, 0x23, 0x31, 0x24, 0x32, 0x33, 0x26, 0x34, 0x27, 0x35}, high[] = {0x10, 0x03, 0x11, 0x04, 0x12, 0x13, 0x06, 0x14, 0x07, 0x15, 0x08, 0x16, 0x17, 0x0A, 0x18, 0x0B, 0x19, 0x1A, 0x0D, 0x1B};
    int n = 0; for (int k : low) m[k] = n++; n = 12; for (int k : high) m[k] = n++; return m;
}

class Screen {
public:
    static constexpr int W = 480, H = 270, ROWS = 8, MINE = 8;
    uint32_t fb[W * H];
    std::vector<Sound> own; std::string ownName;      // ownName: the sound on is one of your own
    Screen(Shared& s, Actions& a) : S(s), A(a) { follow(); }

    void draw() {
        if (S.seen != S.foreign) { S.seen = S.foreign; S.past.clear(); S.future.clear(); } clock++; if (said > 0) said--;
        int pr = S.preset; if (pr != lastPreset) { ownName.clear(); follow(); }
        rect(0, 0, W, H, 0x181a1e); if (hint > 0) hint--; header(); tabs(); list(); scope(); rows(); keyboard();
    }
    // ---- undo: one step is one thing done, from pressing the button to letting go ----
    bool undo(bool redo) {      // false when there is nothing to take back
        if (held >= 0 || S.seen != S.foreign) return held >= 0; auto &from = redo ? S.future : S.past, &to = redo ? S.past : S.future; if (from.empty()) return false;
        Change c = from.back(); from.pop_back(); c.wheel = -1; const Moment &a = redo ? c.before : c.after, &b = redo ? c.after : c.before; learn = -1; sure = -1; const char* what = "SOUND"; bool sound = a.preset != b.preset || a.ownName != b.ownName;
        std::vector<int> ids; for (int i = 0; i < P_COUNT; i++) if (a.v[i] != b.v[i]) { S.p[i] = b.v[i]; ids.push_back(i); }      // only what this step changed
        if (sound) { S.preset = b.preset; ownName = b.ownName; follow(); A.loaded(); }
        else for (int i : ids) { A.beginEdit(i); A.edit(i); A.endEdit(i); if (i != P_LEGATO || ids.size() == 1) what = nameOfSetting(i); }
        if (!same(a.own, b.own)) { own = b.own; what = "MY SOUNDS"; A.saveOwn(own); }
        if (a.keymap != b.keymap) { keysUp(); keymap = b.keymap; names.clear(); what = "KEYS"; A.saveKeys(keymap); }
        if (!same(a.own, b.own) || (sound && !ownName.empty())) { tab = own.empty() && ownName.empty() ? tab : MINE; for (int i = 0; i < (int)own.size(); i++) if (own[i].name == ownName) scroll = i - ROWS / 2; }
        clampScroll(); to.push_back(c); message = std::string(redo ? "REDO: " : "UNDO: ") + what; said = 45; return true;
    }

    // ---- the computer keyboard as a piano ----
    std::map<int, int> keymap = defaultKeys(); bool typing = false; int base() const { return 48 + 12 * S.octave; }      // keymap: key -> semitones above base
    void setOctave(int o) { S.octave = std::max(-3, std::min(3, o)); learn = -1; }
    void setTyping(bool on) { if (!on) keysUp(); typing = on; learn = -1; hint = on ? 240 : 0; names.clear(); }
    bool typed(int code, bool on) {      // true when the key was for us
        if (!on) { auto i = sounding.find(code); if (i == sounding.end()) return false; int n = i->second; sounding.erase(i); for (auto& q : sounding) if (q.second == n) return true; A.note(n, 0, false); return true; }
        if (learn >= 0) {
            if (code == KEY_LEFT || code == KEY_RIGHT) return true;
            mark(); if (code != KEY_ESC) { for (auto i = keymap.begin(); i != keymap.end();) i = i->second == learn - base() ? keymap.erase(i) : std::next(i); if (code != KEY_BACK) keymap[code] = learn - base(); names.clear(); A.saveKeys(keymap); }
            learn = -1; done(); return true;
        }
        if (!typing) return false;
        if (code == KEY_LEFT || code == KEY_RIGHT) { setOctave(S.octave + (code == KEY_LEFT ? -1 : 1)); return true; }
        auto i = keymap.find(code); if (i == keymap.end()) return false; if (sounding.count(code)) return true;      // the key repeats while it is held
        int n = base() + i->second; if (n < 0 || n > 127) return true; sounding[code] = n; A.note(n, .8f, true); return true;
    }
    void keysUp() { for (auto& q : sounding) A.note(q.second, 0, false); sounding.clear(); }
    void rightDown(int x, int y) {
        if (in(x, y, 8, 5, 48, 24)) { mark(); keymap = defaultKeys(); setTyping(true); A.saveKeys(keymap); done(); return; }
        int n = noteAt(x, y); if (n >= 0) { if (!typing) setTyping(true); learn = n; }
    }

    void down(int x, int y) { mark(); pressed(x, y); done(); }
    void pressed(int x, int y) {
        mx = x; my = y; learn = -1;
        if (in(x, y, 8, 5, 48, 24)) { setTyping(!typing); return; }
        if (in(x, y, 60, 5, 84, 24)) { setOctave(x < 78 ? S.octave - 1 : x >= 126 ? S.octave + 1 : 0); return; }
        if (in(x, y, 148, 5, 233, 24)) { if (x < 172) step(-1); else if (x > 356) step(1); return; }
        if (in(x, y, 420, 5, 56, 24)) { grab(100, x); return; }
        for (int k = 0; k <= MINE; k++) if (in(x, y, 8, tabY(k), 94, 18)) { tab = k; scroll = 0; sure = -1; return; }
        if (in(x, y, 106, 34, 127, 148)) {
            int i = (y - 37) / 18 + scroll; if (y < 37 || i >= count()) return;
            if (tab == MINE && x > 214) { if (sure == i) { own.erase(own.begin() + i); sure = -1; clampScroll(); A.saveOwn(own); } else sure = i; return; }
            pick(i); return;
        }
        if (in(x, y, 106, 182, 127, 22)) {
            if (x < 124) scroll--; else if (x > 214) scroll++; else save();
            clampScroll(); return;
        }
        if (in(x, y, 237, 84, 236, 120)) { int r = rowAt(x, y); if (r >= 0) grab(r, x); return; }
        press(noteAt(x, y));
    }
    void move(int x, int y) { mx = x; my = y; if (held >= 0) drag(x); else if (key >= 0) { int n = noteAt(x, y); if (n != key) { release(); press(n); } } }
    void up() { if (held >= 0) { eachParam([&](int id) { A.endEdit(id); }); held = -1; done(); } release(); }
    void wheel(int x, int y, int d) { mark(); int r = in(x, y, 148, 5, 233, 24) ? 200 : in(x, y, 237, 84, 236, 120) ? rowAt(x, y) : -1; turning = r; turned(x, y, d); done(); turning = -1; }
    void turned(int x, int y, int d) {
        if (in(x, y, 106, 34, 127, 170)) { scroll -= d; clampScroll(); }
        else if (in(x, y, 60, 5, 84, 24)) setOctave(S.octave + d); else if (in(x, y, 148, 5, 233, 24)) step(-d);
        else if (in(x, y, 237, 84, 236, 120) && held < 0) { int r = rowAt(x, y); if (r >= 0) { held = r; eachParam([&](int id) { A.beginEdit(id); }); setRow(rowValue(r) + d * (R(r).wave ? 1 / 3. : .03)); up(); } }
    }
    void step(int d) {      // through everything there is, one category after the other
        if (ownName.empty()) { int i = (S.preset + d + N_PRESETS) % N_PRESETS; S.load(i); A.loaded(); follow(); }
        else if (!own.empty()) { int i = 0; for (int k = 0; k < (int)own.size(); k++) if (own[k].name == ownName) i = k; pick((i + d + (int)own.size()) % (int)own.size()); }
    }
private:
    Shared& S; Actions& A; int tab = 0, scroll = 0, sure = -1, held = -1, key = -1, mx = 0, my = 0, lastPreset = 0, learn = -1, hint = 0; std::map<int, int> sounding; std::map<int, std::string> names;
    static constexpr int NONE = -9999; static constexpr size_t STEPS = 100;
    Moment before; bool marked = false; int turning = -1, clock = 0, lastTurn = -99, said = 0; std::string message;
    static bool same(const std::vector<Sound>& a, const std::vector<Sound>& b) { return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const Sound& x, const Sound& y) { return x.name == y.name && std::equal(std::begin(x.v), std::end(x.v), std::begin(y.v)); }); }
    Moment now() const { Moment m; for (int i = 0; i < P_COUNT; i++) m.v[i] = S.p[i]; m.preset = S.preset; m.ownName = ownName; m.own = own; m.keymap = keymap; return m; }
    void mark() { if (!marked && held < 0) { before = now(); marked = true; } }
    void done() {
        if (!marked || held >= 0) return; marked = false; Moment m = now(); if (std::equal(m.v, m.v + P_COUNT, before.v) && m.preset == before.preset && m.ownName == before.ownName && same(m.own, before.own) && m.keymap == before.keymap) return;
        if (turning >= 0 && S.future.empty() && !S.past.empty() && S.past.back().wheel == turning && clock - lastTurn < 20) S.past.back().after = m;      // the wheel still turning
        else { S.past.push_back({before, m, turning}); if (S.past.size() > STEPS) S.past.erase(S.past.begin()); }
        S.future.clear(); lastTurn = clock; said = 0;
    }
    const char* nameOfSetting(int id) const { if (id == P_OUT) return "OUT"; if (id == P_LEGATO) id = P_SLIDE; int n; const Row* q = table(n); for (int i = 0; i < n; i++) if (q[i].id == id) return q[i].name; return "SOUND"; }
    struct Row { const char* name; int id; uint32_t c; bool wave; };
    static constexpr uint32_t WHITE = 0xe8e6dc, YELLOW = 0xffc24a, GREEN = 0x7be08a, PINK = 0x5ac8e0, BLUE = 0xb8a0f0, ORANGE = 0xf0805a, GREY = 0x868a90, DIM = 0x2e3238;

    static bool in(int x, int y, int a, int b, int w, int h) { return x >= a && x < a + w && y >= b && y < b + h; }
    static int tabY(int k) { return 38 + k * 18; }
    int kind() const { return (int)S.p[P_KIND].load(); }
    const Row* table(int& n) const {
        static const Row C[] = {{"WAVE A", P_WAVEA, GREEN, true}, {"DECAY", P_DECA, GREEN}, {"SUSTAIN", P_SUSA, GREEN}, {"WAVE B", P_WAVEB, PINK, true}, {"PITCH", P_PITCH, PINK}, {"LEVEL", P_LEVB, PINK}, {"DECAY", P_DECB, PINK}, {"SUSTAIN", P_SUSB, PINK},
            {"ATTACK", P_ATT, YELLOW}, {"RELEASE", P_REL, YELLOW}, {"VIBRATO", P_VIB, YELLOW}, {"SLIDE", P_SLIDE, YELLOW}, {"ECHO", P_ETIME, ORANGE}, {"REPEAT", P_EREP, ORANGE}};
        static const Row B[] = {{"LOW OCT", P_LOW, BLUE}, {"METAL", P_METAL, BLUE}, {"RING", P_RING, BLUE}, {"TOUCH", P_VELO, YELLOW}, {"ECHO", P_ETIME, ORANGE}, {"REPEAT", P_EREP, ORANGE}};
        static const Row D[] = {{"KICK", P_KICK, GREEN}, {"SNARE", P_SNARE, PINK}, {"HAT", P_HAT, YELLOW}, {"CRASH", P_CRASH, BLUE}, {"ECHO", P_ETIME, ORANGE}, {"REPEAT", P_EREP, ORANGE}};
        if (kind() == CHIP) return n = 14, C; n = 6; return kind() == BELL ? B : D;
    }
    Row R(int r) const { if (r == 100) return {"OUT", P_OUT, GREEN, false}; int n; const Row* q = table(n); return q[std::min(r, n - 1)]; }
    int split() const { return kind() == CHIP ? 8 : 4; }      // rows in the left column
    int rowX(int r) const { return r < split() ? 301 : 420; }      // where its blocks start
    int rowY(int r) const { return (kind() == CHIP ? 89 : 98) + (r < split() ? r : r - split()) * (kind() == CHIP ? 14 : 20); }
    int rowAt(int x, int y) const { int n, h = kind() == CHIP ? 14 : 20; table(n); for (int r = 0; r < n; r++) if ((x < 357) == (r < split()) && y >= rowY(r) && y < rowY(r) + h) return r; return -1; }
    double rowValue(int r) const { Row q = R(r); return q.id == P_SLIDE && S.p[P_LEGATO] < .5f ? 0 : toNorm(q.id, S.p[q.id]); }
    template <class F> void eachParam(F f) { int id = R(held).id; f(id); if (id == P_SLIDE) f(P_LEGATO); }
    void grab(int r, int x) { held = r; eachParam([&](int id) { A.beginEdit(id); }); drag(x); }
    void drag(int x) { if (held == 100) setRow((x - 424) / 46.); else if (R(held).wave) setRow(std::floor((x - rowX(held)) / 12.5) / 3); else setRow((x - rowX(held)) / 49.); }
    void setRow(double n) {
        n = std::min(1., std::max(0., n)); Row q = R(held); float v = toPlain(q.id, n); if (q.id == P_PITCH) v = std::round(v);
        if (q.id == P_SLIDE) { S.p[P_LEGATO] = n > 0 ? 1.f : 0.f; if (n <= 0) v = S.p[P_SLIDE]; }
        S.p[q.id] = v; eachParam([&](int id) { A.edit(id); });
    }
    void follow() { lastPreset = S.preset; tab = PRESETS[lastPreset].tab; int f = first(tab); scroll = 0; if (lastPreset - f >= ROWS) scroll = lastPreset - f - ROWS + 1; sure = -1; }
    int first(int g) const { int i = 0; while (i < N_PRESETS && PRESETS[i].tab != g) i++; return i; }
    int count() const { if (tab == MINE) return (int)own.size(); int n = 0; for (auto& q : PRESETS) n += q.tab == tab; return n; }
    void clampScroll() { scroll = std::max(0, std::min(scroll, count() - ROWS)); }
    void pick(int i) {
        sure = -1;
        if (tab == MINE) { if (i >= (int)own.size()) return; for (int k = 0; k < 25; k++) S.p[k + 1] = own[i].v[k]; ownName = own[i].name; }
        else { S.load(first(tab) + i); lastPreset = S.preset; ownName.clear(); }
        A.loaded();
    }
    void save() {
        std::string base = ownName.empty() ? std::string(PRESETS[S.preset].name) : ownName, n = base; int k = 2;
        while (std::any_of(own.begin(), own.end(), [&](const Sound& s) { return s.name == n; })) n = base + " " + std::to_string(k++);
        Sound s; s.name = n; for (int i = 0; i < 25; i++) s.v[i] = S.p[i + 1]; own.push_back(s); ownName = n; tab = MINE; scroll = 999; clampScroll(); A.saveOwn(own);
    }
    void press(int n) { if (n < 0) return; key = n; A.note(n, .8f, true); }
    void release() { if (key >= 0) A.note(key, 0, false); key = -1; }

    // ---- drawing ----
    void px(int x, int y, uint32_t c) { if (x >= 0 && y >= 0 && x < W && y < H) fb[y * W + x] = c; }
    void rect(int x, int y, int w, int h, uint32_t c) { for (int b = std::max(0, y); b < std::min(H, y + h); b++) for (int a = std::max(0, x); a < std::min(W, x + w); a++) fb[b * W + a] = c; }
    void box(int x, int y, int w, int h, uint32_t c = WHITE, uint32_t f = 0) { rect(x, y, w, h, c); rect(x + 2, y + 2, w - 4, h - 4, f); }
    static const uint16_t* glyph(char c) { static uint16_t g[95][17]; static bool ok = (memcpy(g, FONT, sizeof g), true); (void)ok; int i = c - 32; return g[i < 0 || i > 94 ? 31 : i]; }
    int width(const std::string& s) { int w = 0; for (char c : s) w += glyph(c)[16]; return w; }
    void text(int x, int y, const std::string& s, uint32_t c, int right = 1 << 20) {
        for (char q : s) { const uint16_t* g = glyph(q); if (x + g[16] > right) return; for (int b = 0; b < 16; b++) for (int a = 0; a < 16; a++) if (g[b] >> a & 1) px(x + a, y + b, c); x += g[16]; }
    }
    void header() {
        box(8, 5, 48, 24, typing ? YELLOW : WHITE, typing ? YELLOW : 0); text(32 - width("TYPE") / 2, 9, "TYPE", typing ? 0 : WHITE);
        box(148, 5, 233, 24); std::string s = ownName.empty() ? std::string(TABS[PRESETS[S.preset].tab]) + "  -  " + PRESETS[S.preset].name : "MINE  -  " + ownName;
        if (held >= 0) s = std::string(R(held).name) + "   " + value(R(held).id);
        static const char* const NOTE[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}; bool say = held >= 0 || learn >= 0 || hint > 0 || said > 0;
        if (learn >= 0) s = std::string("PRESS A KEY FOR ") + NOTE[learn % 12] + std::to_string(learn / 12 - 1); else if (held < 0 && said > 0) s = message; else if (held < 0 && hint > 0) s = hint > 120 ? "ARROW KEYS: OCTAVE" : "RIGHT-CLICK: SET A KEY";
        text(std::max(166, 264 - width(s) / 2), 9, s, say ? WHITE : YELLOW, 364);
        for (int i = 0; i < 7; i++) { rect(156 + i, 17 - i, 1, 1 + 2 * i, WHITE); rect(372 - i, 17 - i, 1, 1 + 2 * i, WHITE); }
        int o = S.octave; char q[12]; snprintf(q, sizeof q, o ? "OCT %+d" : "OCT %d", o); box(60, 5, 84, 24); text(102 - width(q) / 2, 9, q, o ? YELLOW : WHITE);
        rect(66, 16, 8, 2, o > -3 ? WHITE : DIM); rect(130, 16, 8, 2, o < 3 ? WHITE : DIM); rect(133, 13, 2, 8, o < 3 ? WHITE : DIM);
        text(392, 9, "OUT", GREY); double n = toNorm(P_OUT, S.p[P_OUT]) * 8; for (int k = 0; k < 8; k++) { rect(424 + k * 6, 10, 4, 13, DIM); rect(424 + k * 6, 10, (int)std::round(4 * std::min(1., std::max(0., n - k))), 13, GREEN); }
    }
    std::string value(int id) {
        static const char* WV[] = {"THIN PULSE", "PULSE", "SQUARE", "TRIANGLE"}; float v = S.p[id]; char b[48];
        if (id == P_WAVEA || id == P_WAVEB) return WV[(int)v]; if (id == P_SLIDE && S.p[P_LEGATO] < .5f) return "OFF";
        std::string u = RANGES[id].unit; for (char& c : u) c = (char)toupper(c);
        snprintf(b, sizeof b, id == P_ETIME ? "%.3g %s" : id == P_VIB || id == P_ATT || id == P_OUT ? "%.1f %s" : id == P_PITCH ? "%+.0f %s" : "%.0f %s", v, id == P_PITCH ? "SEMITONES" : u.c_str()); return b;
    }
    void tabs() {
        int on = ownName.empty() ? PRESETS[S.preset].tab : MINE;
        box(8, 34, 94, 170);
        for (int k = 0; k <= MINE; k++) { int y = tabY(k); if (k == tab) rect(11, y, 88, 17, YELLOW); text(14, y, k == MINE ? "MINE" : TABS[k], k == tab ? 0 : k == on ? YELLOW : WHITE, 101); }
    }
    void list() {
        box(106, 34, 127, 170); int n = count(), f = first(tab);
        for (int r = 0; r < ROWS && r + scroll < n; r++) {
            int i = r + scroll, y = 37 + r * 18; std::string s = tab == MINE ? own[i].name : PRESETS[f + i].name; bool on = tab == MINE ? s == ownName : ownName.empty() && f + i == S.preset;
            if (on) rect(110, y, 119, 17, YELLOW); text(116, y, s, on ? 0 : WHITE, tab == MINE ? 214 : 228);
            if (tab == MINE) text(sure == i ? 218 : 219, y, sure == i ? "?" : "x", sure == i ? 0xff4d6a : on ? 0x5a3c00 : GREY);
        }
        if (!n) { text(116, 60, "NOTHING YET.", GREY); text(116, 78, "SAVE A SOUND", GREY); text(116, 96, "BELOW.", GREY); }
        rect(110, 182, 119, 1, 0x4a4e56); text(169 - width("SAVE IT") / 2, 185, "SAVE IT", hot(126, 183, 86, 20) ? YELLOW : GREY);
        for (int i = 0; i < 5; i++) { if (scroll > 0) rect(115 - i, 190 + i, 1 + 2 * i, 1, WHITE); if (scroll < n - ROWS) rect(223 - i, 194 - i, 1 + 2 * i, 1, WHITE); }
    }
    bool hot(int x, int y, int w, int h) const { return in(mx, my, x, y, w, h); }
    void scope() {      // the sound itself, as it leaves the plugin
        box(237, 34, 236, 46); rect(239, 57, 232, 1, DIM); for (int x = 0; x < 9; x++) rect(267 + x * 22, 56, 1, 3, 0x4a4e56);
        unsigned at = S.waveAt - 464; for (int k = 0; k < 1500; k++) if (S.wave[(at - k) & 4095] >= 0 && S.wave[(at - k - 1) & 4095] < 0) { at -= k; break; }      // start where the wave goes up through zero
        int old = 57; for (int x = 0; x < 232; x++) { int y = 57 - (int)std::round(18 * std::tanh(3.5 * S.wave[(at + 2 * x) & 4095])); if (!x) old = y; rect(239 + x, std::min(old, y), 1, std::abs(old - y) + 1, GREEN); old = y; }
    }
    void rows() {
        box(237, 84, 236, 120); int n; const Row* q = table(n);
        for (int r = 0; r < n; r++) {
            int y = rowY(r), x0 = rowX(r); bool on = held == r; text(x0 - 57, y - 2, q[r].name, on ? YELLOW : q[r].wave ? q[r].c : WHITE);
            if (q[r].wave) {
                rect(x0, y + 1, 49, 10, 0x101214); int w = (int)S.p[q[r].id], old = -1;
                for (int x = 0; x < 49; x++) { double p = (x % 16) / 16.; int h = w == 3 ? (int)std::round(16 * std::fabs(p - .5)) : p < (w == 0 ? .125 : w == 1 ? .25 : .5) ? 0 : 7; if (old < 0) old = h; for (int k = std::min(old, h); k <= std::max(old, h); k++) px(x0 + x, y + 2 + k, q[r].c); old = h; }
            } else {
                double v = rowValue(r) * 10, lo = q[r].id == P_PITCH ? std::min(5., v) : 0, hi = q[r].id == P_PITCH ? std::max(5., v) : v;
                for (int k = 0; k < 10; k++) { rect(x0 + k * 5, y + 1, 4, 9, DIM); int a = (int)std::round(4 * std::max(0., std::min(1., lo - k))), b = (int)std::round(4 * std::max(0., std::min(1., hi - k))); if (b > a) rect(x0 + k * 5 + a, y + 1, b - a, 9, q[r].c); }
                if (q[r].id == P_PITCH) rect(x0 + 24, y, 1, 11, WHITE);
            }
        }
    }
    int white(int k) const { static const int s[] = {0, 2, 4, 5, 7, 9, 11}; return 36 + 12 * S.octave + k / 7 * 12 + s[k % 7]; }
    static bool black(int k) { k %= 7; return k != 2 && k != 6; }
    int noteAt(int x, int y) const {
        if (!in(x, y, 11, 211, 461, 51)) return -1;
        if (y < 241) for (int k = 0; k < 32; k++) if (black(k) && in(x, y, 20 + k * 14, 211, 9, 31)) return white(k) + 1;
        int k = (x - 11) / 14; return k < 33 ? white(k) : -1;
    }
    const std::string& nameOf(int note) {      // the computer key that plays this note
        if (names.empty()) { names[NONE] = ""; for (auto& q : keymap) if (!names.count(q.second)) { std::string s = A.keyName(q.first); names[q.second] = s.size() == 1 && s[0] > 32 && s[0] < 127 ? s : "-"; } }
        auto i = names.find(note - base()); return i == names.end() ? names[NONE] : i->second;
    }
    void keyboard() {
        box(8, 208, 465, 57);
        auto dot = [&](int n, int x, int y) { if (kind() == DRUMS) { uint32_t c = n == 36 ? GREEN : n == 38 ? PINK : n == 42 ? 0xe0b000 : n == 49 ? BLUE : 0; if (c) rect(x, y, 4, 4, c); } };
        for (int k = 0; k < 33; k++) { int x = 11 + k * 14, n = white(k); bool on = S.keys[n]; rect(x, 211, 13, 51, on ? YELLOW : 0xe8e6dc); rect(x, on ? 260 : 257, 13, on ? 2 : 5, on ? 0xb07a20 : 0x9a9890); if (typing) { const std::string& q = nameOf(n); if (n == learn) rect(x, 244, 13, 13, ORANGE); text(x + 7 - width(q) / 2, 242, q, 0x181a1e); } else if (n % 12 == 0) rect(x + 5, 250, 3, 3, on ? 0xb07a20 : 0xb4b2a8); dot(n, x + 4, typing ? 237 : 243); }
        for (int k = 0; k < 32; k++) if (black(k)) { int x = 20 + k * 14, n = white(k) + 1; bool on = S.keys[n]; rect(x, 211, 9, 31, on ? ORANGE : 0x0c0d0f); rect(x + 1, 211, 7, on ? 30 : 27, on ? 0xffa860 : 0x34383e); if (typing) { const std::string& q = nameOf(n); if (n == learn) rect(x + 1, 224, 7, 13, ORANGE); text(x + 5 - width(q) / 2, 222, q, on ? 0 : WHITE); dot(n, x + 3, 218); } else dot(n, x + 3, 231); }
    }
};
