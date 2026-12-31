// DD11 as a program of its own.
#include "core.h"
struct App : Player {
    Core C; struct Face : Front { using Front::Front; void beginEdit(int) override {} void edit(int) override {} void endEdit(int) override {} void loaded() override {} } F{C}; double rate = 0;
    App() { F.scr.setTyping(true); }
    void render(float* out, int n, double r) override { if (r != rate) { rate = r; C.E.prepare(r); } C.begin(120); unsigned w = C.S.waveAt; for (int i = 0; i < n; i++) { float x = C.E.next(); C.S.wave[w++ & 4095].store(x, std::memory_order_relaxed); out[2 * i] = out[2 * i + 1] = std::max(-1.f, std::min(1.f, x)); } C.S.waveAt = w; }
    void midi(int s, int a, int b) override { int k = s & 0xF0; if (k == 0x90) C.play(a, b / 127.f, b > 0); else if (k == 0x80) C.play(a, 0, false); else if (k == 0xB0 && a == 123) for (int i = 0; i < 128; i++) if (C.S.keys[i]) C.play(i, 0, false); }
};
int main(int n, char** a) { App& app = *new App;      /* never taken down: the sound may still be running at the end */ return runProgram("DD11 Synth", app.F, app, n > 1 && std::string(a[1]) == "--test"); }
