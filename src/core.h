// The sound and everything around the screen that the plugin and the program share.
#pragma once
#include "platform.h"
#include "screen.h"

struct Core {
    Shared S; Engine E;
    struct Msg { int n; float vel; bool on; }; Msg queue[256]; std::atomic<unsigned> qIn{0}, qOut{0}; std::atomic_flag busy = ATOMIC_FLAG_INIT;      // notes from the screen and from MIDI to the sound
    void play(int n, float v, bool on) { while (busy.test_and_set(std::memory_order_acquire)) {} unsigned i = qIn; if (i - qOut < 256) { queue[i % 256] = {n, v, on}; qIn = i + 1; } busy.clear(std::memory_order_release); }
    void note(int n, float vel, bool on, int ch) { if (n < 0 || n > 127) return; if (on && vel > 0) { E.on(n, vel, ch); S.keys[n] = true; } else { E.off(n, ch); S.keys[n] = false; } }
    void begin(double bpm) { float p[P_COUNT]; for (int i = 0; i < P_COUNT; i++) p[i] = S.p[i]; E.set(p); E.tempo(bpm); while (qOut != qIn) { Msg m = queue[qOut % 256]; qOut = qOut + 1; note(m.n, m.vel, m.on, 0); } }
};

class Front : public Actions, public Canvas {      // the screen, own sounds and own keys, and their files
public:
    Core& C; Screen scr;
    Front(Core& c) : C(c), scr(c.S, *this) { read(); }
    void note(int n, float v, bool on) override { C.play(n, v, on); }
    const uint32_t* tick() override { scr.draw(); return scr.fb; }
    void mouse(int what, int x, int y) override { if (!what) scr.move(x, y); else if (what == 1) scr.down(x, y); else if (what == 2) scr.up(); else scr.rightDown(x, y); }
    void wheel(int x, int y, int d) override { scr.wheel(x, y, d); }
    bool key(int code, bool down) override { return scr.typed(code, down); }
    bool undo(bool redo) override { return scr.undo(redo); }
    void blur() override { scr.keysUp(); }
    std::string keyName(int code) override { return ::keyName(code); }
    void saveOwn(const std::vector<Sound>& l) override {
        FILE* f = openFile("my sounds.txt", true); if (!f) return;
        for (auto& s : l) { fprintf(f, "%s|", s.name.c_str()); for (float v : s.v) fprintf(f, " %.7g", v); fprintf(f, "\n"); } bool ok = !ferror(f); if (fclose(f) == 0 && ok) keepFile("my sounds.txt");
    }
    void saveKeys(const std::map<int, int>& k) override {
        FILE* f = openFile("my keys.txt", true); if (!f) return;
        for (auto& q : k) fprintf(f, "%d %d\n", q.first, q.second); bool ok = !ferror(f); if (fclose(f) == 0 && ok) keepFile("my keys.txt");
    }
private:
    void read() {
        if (FILE* f = openFile("my sounds.txt", false)) {
            char line[1024];
            while (fgets(line, sizeof line, f)) { char* q = strchr(line, '|'); if (!q) continue; *q++ = 0; Sound s; s.name = std::string(line).substr(0, 31); int k = 0; for (; k < 25; k++) { char* e; s.v[k] = strtof(q, &e); if (e == q || !std::isfinite(s.v[k])) break; s.v[k] = std::min(RANGES[k + 1].hi, std::max(RANGES[k + 1].lo, s.v[k])); q = e; } if (k == 25) scr.own.push_back(s); }
            fclose(f);
        }
        if (FILE* f = openFile("my keys.txt", false)) { std::map<int, int> m; int a, b; while (fscanf(f, "%d %d", &a, &b) == 2) if (a > 0 && a < 512 && b > -128 && b < 128) m[a] = b; fclose(f); if (!m.empty()) scr.keymap = m; }
    }
};
