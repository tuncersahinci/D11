#pragma once
#include <atomic>
#include <cmath>

// Clicks on the beat, the first of four higher, and counts four of them before a loop starts.
class Metronome {
public:
    std::atomic<bool> on{false}, countIn{false}, flash{false};      // flash: it has just clicked
    std::atomic<int> counting{0};                                    // beats until the loop starts
    void count() { ask = 4; }
    void cancel() { ask = -1; }
    void restart() { left = 0; beat = 0; }
    void silence() { ask = 0; counting = 0; loud = 0; flash = false; restart(); }

    float next(double rate, int bpm, bool& over) {      // over: the count ends with this sample
        if (int a = ask.exchange(0, std::memory_order_relaxed)) { counting = a > 0 ? a : 0; begun = false; restart(); }
        if (!on && !counting) { flash = false; restart(); }
        else {
            double length = rate * 60 / bpm;
            if (left <= 0) {
                if (counting && begun && --counting == 0) { over = true; beat = 0; }
                begun = true;
                if (on || counting) { pitch = beat++ % 4 ? .13f : .2f; phase = 0; loud = .35f; }      // about 1000 and 1500 Hz
                left += length;
            }
            flash = left > length * .8; left--;
        }
        if (loud < .0005f) return 0;
        phase += pitch * (float)(48000 / rate); loud *= .9985f; return std::sin(phase) * loud;
    }

private:
    std::atomic<int> ask{0}; double left = 0; unsigned beat = 0; bool begun = false; float pitch = 0, phase = 0, loud = 0;
};
