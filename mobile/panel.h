#pragma once
#include "pixels.h"
#include "rig.h"

struct Face : Front {
    using Front::Front;
    void beginEdit(int) override {} void edit(int) override {} void endEdit(int) override {} void loaded() override {}
};

// The original screen without its piano. "keys" leaves only the header, for a phone where not everything fits.
class Panel {
public:
    static constexpr int W = Screen::W, HEAD = 32, FULL = 206;
    enum Tap { NOTHING, SETTINGS, MESSAGE };
    bool keysOnly = true, roomy = false;      // roomy: everything fits, nothing to switch
    bool settings = false; std::string say;      // settings: the app has a screen for them, and a button where nothing has to be switched. say: shown in place of the sound's name
    explicit Panel(Face& f) : F(f) {}

    int draw(uint32_t* out) {
        const uint32_t* fb = F.tick(); int h = keysOnly && !roomy ? HEAD : FULL; std::copy(fb, fb + W * h, out); Pixels p{out, W, h};
        if (roomy && settings) p.gear(8, 5, 48, 24, p.WHITE); else if (roomy) p.rect(8, 5, 48, 24, p.BACK); else p.button(8, 5, 48, 24, keysOnly ? "SOUND" : "KEYS", 0, p.YELLOW);
        if (!say.empty()) { p.rect(165, 7, 200, 20, 0); p.text(std::max(166, 264 - p.width(say) / 2), 9, say, p.WHITE, 364); }
        p.opaque(); return h;
    }
    int down(int x, int y) {
        if (x < 58 && y < HEAD) { if (roomy && settings) return SETTINGS; keysOnly = !keysOnly && !roomy; }
        else if (!say.empty() && y < HEAD && x >= 165 && x < 365) return MESSAGE;
        else F.mouse(1, x, y);
        return NOTHING;
    }
    void move(int x, int y) { F.mouse(0, x, y); }
    void up() { F.mouse(2, 0, 0); F.mouse(0, -1, -1); }

private:
    Face& F;
};

// The row of controls that the original doesn't have.
class Bar {
public:
    enum Tap { NOTHING, RECORD, STATUS, SETTINGS };
    bool settings = false, gear = false;      // settings: the status is on a screen of its own, which leaves room to clear the loop. gear: with the button for it
    std::string status; bool connected = false, news = false;
    Bar(Rig& s, Face& f) : S(s), F(f) {}

    int draw(uint32_t* out, int w) {      // one row, or two when it is narrow
        place(w); Pixels p{out, w, h}; p.rect(0, 0, w, h, p.BACK);
        static const char* const MODE[] = {"ARP OFF", "ARP UP", "ARP DOWN", "ARP BOTH", "ARP RAND", "ARP CHIP"};
        int m = S.drums() ? Arp::OFF : S.arp.mode.load(); p.button(arp.x, arp.y, arp.w, H, MODE[m], p.WHITE, m ? p.YELLOW : 0);
        p.button(bpm.x, bpm.y, bpm.w, H, std::to_string(S.arp.bpm) + " BPM", p.WHITE);
        p.rect(bpm.x + 6, bpm.y + H / 2 - 1, 7, 2, p.WHITE); p.rect(bpm.x + bpm.w - 13, bpm.y + H / 2 - 1, 7, 2, p.WHITE); p.rect(bpm.x + bpm.w - 11, bpm.y + H / 2 - 4, 2, 7, p.WHITE);
        bool on = S.recorder.on; char t[32]; long s = S.recorder.frames / 48000; snprintf(t, sizeof t, "%ld:%02ld", s / 60, s % 60); p.box(rec.x, rec.y, rec.w, H, on ? p.RED : p.WHITE, 0);
        const char* r = on ? t : "REC"; int wide = p.width(r), dot = 12 + wide <= rec.w - 4 ? 12 : 0, at = rec.x + (rec.w - dot - wide + 1) / 2;      // from ten minutes on the time may need all the room
        if (dot) for (int y = -3; y <= 3; y++) { int c = std::abs(y) == 3 ? 1 : std::abs(y) == 2 ? 2 : 3; p.rect(at + 3 - c, rec.y + H / 2 + y, 2 * c + 1, 1, p.RED); }
        p.text(at + dot, rec.y + (H - 16) / 2, r, on ? p.RED : p.WHITE);
        static const char* const LOOP[] = {"LOOP", "END", "LOOP", "ADDING"}; static const char* const NEXT[] = {"LOOP", "END LOOP", "ADD MORE", "DONE"};      // NEXT: what a tap does
        int l = S.looper.state; uint32_t c = l == Looper::EMPTY ? p.WHITE : l == Looper::PLAYING ? p.GREEN : p.RED;
        p.button(loop.x, loop.y, loop.w, H, (settings ? NEXT : LOOP)[l], c); p.rect(loop.x + 2, loop.y + H - 4, (int)((loop.w - 4) * S.looper.progress), 2, c);
        p.button(undo.x, undo.y, undo.w, H, "UNDO", F.C.S.past.empty() ? p.DIM : p.WHITE); p.button(redo.x, redo.y, redo.w, H, "REDO", F.C.S.future.empty() ? p.DIM : p.WHITE);
        if (settings) { p.button(clear.x, clear.y, clear.w, H, "CLEAR", l ? p.WHITE : p.DIM); if (gear) p.gear(cog.x, cog.y, cog.w, H, p.WHITE); p.opaque(); return h; }
        p.rect(info.x, info.y + H / 2 - 3, 6, 6, connected ? p.GREEN : p.DIM); p.text(info.x + 11, info.y + (H - 16) / 2, l < Looper::PLAYING || news ? status : w < 480 ? "HOLD LOOP TO CLEAR IT" : "HOLD: CLEAR", connected ? p.WHITE : p.GREY, info.x + info.w);
        p.opaque(); return h;
    }
    int down(int x, int y) {
        auto in = [&](const Place& q) { return x >= q.x - 2 && x < q.x + q.w + 2 && y >= q.y - 2 && y < q.y + H + 2; };
        if (in(arp)) S.arp.mode = (S.arp.mode + 1) % Arp::MODES;
        else if (in(bpm)) { grabbed = x; was = S.arp.bpm; }
        else if (settings && in(loop)) S.looper.tap(); else if (settings && in(clear)) S.looper.clear(); else if (settings && gear && in(cog)) return SETTINGS;      // right away: the loop is as long as between two taps
        else if (in(loop)) looping = true; else if (in(rec)) return RECORD; else if (in(undo)) F.undo(false); else if (in(redo)) F.undo(true); else if (!settings && in(info)) return STATUS;
        return NOTHING;
    }
    void move(int x) { if (grabbed < 0) return; if (std::abs(x - grabbed) > 4) dragged = true; if (dragged) tempo(was + (x - grabbed)); }
    void hold() { if (looping) S.looper.clear(); looping = false; }      // the finger has been down for a while
    void up() { if (looping) S.looper.tap(); looping = false; if (grabbed >= 0 && !dragged) tempo(was + (grabbed < bpm.x + bpm.w / 2 ? -1 : 1)); grabbed = -1; dragged = false; }

private:
    static constexpr int H = 22;
    struct Place { int x, y, w; }; Place arp, bpm, rec, loop, undo, redo, info, clear, cog; int h = 0, grabbed = -1, was = 0; bool dragged = false, looping = false;
    Rig& S; Face& F;
    void tempo(int b) { S.arp.bpm = std::clamp(b, (int)Arp::LOW, (int)Arp::HIGH); }
    void place(int w) {
        if (settings && w >= 480) { arp = {8, 1, 70}; bpm = {81, 1, 92}; rec = {176, 1, 62}; loop = {241, 1, 72}; clear = {316, 1, gear ? 50 : 74}; cog = {369, 1, 21}; undo = {393, 1, 38}; redo = {435, 1, 38}; h = 26; return; }
        if (settings) { arp = {4, 2, 74}; bpm = {82, 2, 90}; rec = {176, 2, 60}; loop = {4, 28, 114}; clear = {122, 28, 114}; undo = {4, 54, 114}; redo = {122, 54, 114}; h = 78; return; }
        if (w >= 480) { arp = {8, 1, 70}; bpm = {81, 1, 92}; rec = {176, 1, 47}; loop = {226, 1, 56}; info = {287, 1, 103}; undo = {393, 1, 38}; redo = {435, 1, 38}; h = 26; }
        else { arp = {4, 2, 74}; bpm = {82, 2, 98}; rec = {184, 2, 52}; loop = {4, 28, 74}; undo = {82, 28, 48}; redo = {132, 28, 48}; info = {6, 54, 230}; h = 78; }
    }
};
