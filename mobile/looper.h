#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

// Repeats what was played, and takes more on top. Buttons are pressed from any thread, the rest happens on the sound's.
class Looper {
public:
    enum State { EMPTY, FIRST, PLAYING, ADDING };
    std::atomic<int> state{EMPTY}; std::atomic<float> progress{0}; bool wrapped = false;      // wrapped: this sample was the last one of the loop

    void prepare(double rate) { fade = (int)(rate * .005); tape.assign((size_t)(rate * 60), 0); length = at = 0; state = EMPTY; ask = 0; }
    void tap() { ask = TAP; }
    void clear() { ask = CLEAR; }
    float next(float x, double beat = 0) {      // beat: samples in one, to end the loop on; 0 ends it right away
        if (int a = ask.exchange(0)) { if (a == TAP && state == FIRST && beat > 0) end = std::min((int)tape.size(), (int)std::lround(std::max(1., std::ceil(at / beat - .15)) * beat)); else press(a); }
        if (end && at >= end) { if (state == FIRST) { int over = at - end; at = end; press(TAP); if (over < length) at = over; } end = 0; }
        switch (state.load(std::memory_order_relaxed)) {
            case EMPTY: return x;
            case FIRST: tape[at++] = x; progress = 0; if (at == (int)tape.size()) press(TAP); return x;
            default: {
                float old = tape[at];
                level += ((state == ADDING ? 1.f : 0.f) - level) * soft; if (level > .0001f) tape[at] += x * level;
                wrapped = ++at == length; if (wrapped) at = 0;
                progress = (float)at / length; return x + old;
            }
        }
    }

private:
    enum { TAP = 1, CLEAR };
    std::vector<float> tape; int length = 0, at = 0, end = 0, fade = 1; float level = 0; std::atomic<int> ask{0}; static constexpr float soft = .005f;
    void press(int a) {
        if (a == CLEAR) { state = EMPTY; at = length = end = 0; progress = 0; return; }
        if (state == EMPTY) { at = 0; state = FIRST; }
        else if (state == FIRST) {
            if (at < 4 * fade) return press(CLEAR);
            length = at; at = 0; level = 0; for (int i = 0; i < fade; i++) { tape[i] *= (float)i / fade; tape[length - 1 - i] *= (float)i / fade; }      // no click where the end meets the start
            state = PLAYING;
        } else state = state == PLAYING ? ADDING : PLAYING;
    }
};
