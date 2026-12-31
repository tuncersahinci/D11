#pragma once
#include <atomic>
#include <cstdint>

// Plays the held notes one after the other. Keys are pressed from any thread, the steps are taken on the sound's.
class Arp {
public:
    enum Mode { OFF, UP, DOWN, BOTH, RANDOM, CHIP, MODES };      // CHIP: so fast that the notes melt into one chord
    static constexpr int LOW = 40, HIGH = 300;
    std::atomic<int> mode{OFF}, bpm{120};
    std::atomic<float> held[128] = {};

    template <class Note> int run(int frames, double rate, bool allowed, Note note) {      // takes what is due now, returns how long nothing else is
        int m = allowed ? mode.load() : OFF;
        if (m != was) { release(note); if (was == OFF || m == OFF) for (int n = 0; n < 128; n++) note(n, 0.f, false); was = m; step = 0; left = 0; }
        if (m == OFF) return frames;
        int have[128], count = 0; for (int n = 0; n < 128; n++) if (held[n] > 0) have[count++] = n;
        if (!count) { release(note); step = 0; left = 0; return std::min(frames, 64); }
        if (left < 1) {
            release(note);
            now = have[pick(m, count)]; note(now, held[now].load(), true); step++;
            left += rate * 60 / bpm / (m == CHIP ? 16 : 4);
        }
        return std::min<int>(frames, (int)left);
    }
    void passed(int frames) { if (left > 0) left -= frames; }

private:
    int was = OFF, now = -1; unsigned step = 0, seed = 7; double left = 0;
    template <class Note> void release(Note note) { if (now >= 0) note(now, 0.f, false); now = -1; }
    int pick(int m, int n) {
        if (m == DOWN) return n - 1 - step % n;
        if (m == BOTH && n > 1) { int i = step % (2 * n - 2); return i < n ? i : 2 * n - 2 - i; }
        if (m == RANDOM) { seed = seed * 1664525 + 1013904223; return (seed >> 16) % n; }
        return step % n;
    }
};
