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
    bool keysOnly = true, roomy = false;      // roomy: everything fits, nothing to switch
    explicit Panel(Face& f) : F(f) {}

    int draw(uint32_t* out) {
        const uint32_t* fb = F.tick(); int h = keysOnly && !roomy ? HEAD : FULL; std::copy(fb, fb + W * h, out); Pixels p{out, W, h};
        if (roomy) p.rect(8, 5, 48, 24, p.BACK); else p.button(8, 5, 48, 24, keysOnly ? "SOUND" : "KEYS", 0, p.YELLOW);
        p.opaque(); return h;
    }
    void down(int x, int y) { if (x < 58 && y < HEAD) keysOnly = !keysOnly && !roomy; else F.mouse(1, x, y); }
    void move(int x, int y) { F.mouse(0, x, y); }
    void up() { F.mouse(2, 0, 0); F.mouse(0, -1, -1); }

private:
    Face& F;
};

// The row of controls that the original doesn't have.
class Bar {
public:
    enum Tap { NOTHING, RECORD, STATUS };
    std::string status; bool connected = false, news = false;
    Bar(Rig& s, Face& f) : S(s), F(f) {}

    int draw(uint32_t* out, int w) {      // one row, or two when it is narrow
        place(w); Pixels p{out, w, h}; p.rect(0, 0, w, h, p.BACK);
        static const char* const MODE[] = {"ARP OFF", "ARP UP", "ARP DOWN", "ARP BOTH", "ARP RAND", "ARP CHIP"};
        int m = S.drums() ? Arp::OFF : S.arp.mode.load(); p.button(arp.x, arp.y, arp.w, H, MODE[m], p.WHITE, m ? p.YELLOW : 0);
        p.button(bpm.x, bpm.y, bpm.w, H, std::to_string(S.arp.bpm) + " BPM", p.WHITE);
        p.rect(bpm.x + 6, bpm.y + H / 2 - 1, 7, 2, p.WHITE); p.rect(bpm.x + bpm.w - 13, bpm.y + H / 2 - 1, 7, 2, p.WHITE); p.rect(bpm.x + bpm.w - 11, bpm.y + H / 2 - 4, 2, 7, p.WHITE);
        bool on = S.recorder.on; char t[32]; long s = S.recorder.frames / 48000; snprintf(t, sizeof t, "%ld:%02ld", s / 60, s % 60); p.box(rec.x, rec.y, rec.w, H, on ? p.RED : p.WHITE, 0);
        for (int y = -3; y <= 3; y++) { int r = std::abs(y) == 3 ? 1 : std::abs(y) == 2 ? 2 : 3; p.rect(rec.x + 11 - r, rec.y + H / 2 + y, 2 * r + 1, 1, p.RED); }
        p.text(rec.x + 19, rec.y + (H - 16) / 2, on ? t : "REC", on ? p.RED : p.WHITE);
        static const char* const LOOP[] = {"LOOP", "END", "LOOP", "ADDING"}; int l = S.looper.state; uint32_t c = l == Looper::EMPTY ? p.WHITE : l == Looper::PLAYING ? p.GREEN : p.RED;
        p.button(loop.x, loop.y, loop.w, H, LOOP[l], c); p.rect(loop.x + 2, loop.y + H - 4, (int)((loop.w - 4) * S.looper.progress), 2, c);
        p.button(undo.x, undo.y, undo.w, H, "UNDO", F.C.S.past.empty() ? p.DIM : p.WHITE); p.button(redo.x, redo.y, redo.w, H, "REDO", F.C.S.future.empty() ? p.DIM : p.WHITE);
        hint = l >= Looper::PLAYING && !news;
        if (!hint && !connected && !news) p.button(info.x, info.y, std::min(info.w, 103), H, status, p.WHITE);
        else { p.rect(info.x, info.y + H / 2 - 3, 6, 6, connected ? p.GREEN : p.DIM); p.text(info.x + 11, info.y + (H - 16) / 2, !hint ? status : w < 480 ? "HOLD LOOP TO CLEAR IT" : "HOLD: CLEAR", connected ? p.WHITE : p.GREY, info.x + info.w); }
        p.opaque(); return h;
    }
    int down(int x, int y) {
        auto in = [&](const Place& q) { return x >= q.x - 2 && x < q.x + q.w + 2 && y >= q.y - 2 && y < q.y + H + 2; };
        if (in(arp)) S.arp.mode = (S.arp.mode + 1) % Arp::MODES;
        else if (in(bpm)) { grabbed = x; was = S.arp.bpm; }
        else if (in(loop)) looping = true; else if (in(rec)) return RECORD; else if (in(undo)) F.undo(false); else if (in(redo)) F.undo(true); else if (in(info) && !hint) return STATUS;
        return NOTHING;
    }
    void move(int x) { if (grabbed < 0) return; if (std::abs(x - grabbed) > 4) dragged = true; if (dragged) tempo(was + (x - grabbed)); }
    void hold() { if (looping) S.looper.clear(); looping = false; }      // the finger has been down for a while
    void up() { if (looping) S.looper.tap(); looping = false; if (grabbed >= 0 && !dragged) tempo(was + (grabbed < bpm.x + bpm.w / 2 ? -1 : 1)); grabbed = -1; dragged = false; }

private:
    static constexpr int H = 22;
    struct Place { int x, y, w; }; Place arp, bpm, rec, loop, undo, redo, info; int h = 0, grabbed = -1, was = 0; bool dragged = false, looping = false, hint = false;
    Rig& S; Face& F;
    void tempo(int b) { S.arp.bpm = std::clamp(b, (int)Arp::LOW, (int)Arp::HIGH); }
    void place(int w) {
        if (w >= 480) { arp = {8, 1, 70}; bpm = {81, 1, 92}; rec = {176, 1, 47}; loop = {226, 1, 56}; info = {287, 1, 103}; undo = {393, 1, 38}; redo = {435, 1, 38}; h = 26; }
        else { arp = {4, 2, 74}; bpm = {82, 2, 98}; rec = {184, 2, 52}; loop = {4, 28, 74}; undo = {82, 28, 48}; redo = {132, 28, 48}; info = {4, 54, 232}; h = 78; }
    }
};
