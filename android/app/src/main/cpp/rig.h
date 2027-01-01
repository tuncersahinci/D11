#pragma once
#include <mutex>
#include "core.h"
#include "arp.h"
#include "looper.h"
#include "midi.h"
#include "recorder.h"

// Everything between the keys and the samples: the original engine with a pedal, an arpeggiator, a limiter and a recorder.
class Rig {
public:
    Core core; Arp arp; Looper looper; Recorder recorder;
    std::atomic<float> peak{0};
    std::atomic<unsigned> played{0};
    std::atomic<bool> piano{false};      // real keys are connected

    void play(int n, float v, bool on) {
        if (n < 0 || n > 127) return;
        arp.held[n] = on ? std::max(v, .01f) : 0; if (on) played++;
        if (!on || arp.mode == Arp::OFF || drums()) core.play(n, v, on);
    }
    bool drums() const { return (int)core.S.p[P_KIND].load() == DRUMS; }      // every key is another drum there: nothing to arpeggiate
    void midi(const uint8_t* b, int n) { std::lock_guard l(lock); in.bytes(b, n); }
    void midiOff() { std::lock_guard l(lock); in.allOff(); }

    void prepare(double r) { if (r == rate) return; rate = r; core.E.prepare(r); looper.prepare(r); }      // the same again after headphones went in or out: play on
    void render(float* out, int n) {
        if (piano) beginWithTouch(); else core.begin(arp.bpm); unsigned w = core.S.waveAt; float top = 0;
        auto note = [this](int k, float v, bool on) { if (on || core.S.keys[k]) core.note(k, v, on, 0); };
        double beat = !drums() && arp.mode != Arp::OFF ? rate * 60 / arp.bpm : 0;
        for (int i = 0; i < n;) {
            int until = i + arp.run(n - i, rate, !drums(), note), from = i;
            for (; i < until; i++) {
                float x = limit(looper.next(core.E.next(), beat)); top = std::max(top, std::fabs(x));
                core.S.wave[w++ & 4095].store(x, std::memory_order_relaxed); recorder.take(x); out[2 * i] = out[2 * i + 1] = x;
            }
            arp.passed(until - from);
        }
        core.S.waveAt = w; peak = std::max(peak.load(), top);
    }
    void silence() {      // only while nothing renders
        midiOff(); looper.clear(); core.qOut = core.qIn.load(); core.E.reset();
        for (auto& k : core.S.keys) k = false;
        for (auto& h : arp.held) h = 0;
    }
    bool lit(int n) const { return n >= 0 && n < 128 && (core.S.keys[n] || arp.held[n] > 0); }

private:
    struct Play { Rig* s; void operator()(int n, float v, bool on) const { s->play(n, v, on); } };
    std::mutex lock; MidiIn<Play> in{Play{this}}; double rate = 0; float gain = 1;
    void beginWithTouch() {      // as Core::begin, with twice the touch: most sounds use half of the range, which feels flat under real keys
        float p[P_COUNT]; for (int i = 0; i < P_COUNT; i++) p[i] = core.S.p[i];
        p[P_VELO] = std::min(100.f, 2 * p[P_VELO]); core.E.set(p); core.E.tempo(arp.bpm);
        while (core.qOut != core.qIn) { auto m = core.queue[core.qOut % 256]; core.qOut = core.qOut + 1; core.note(m.n, m.vel, m.on, 0); }
    }
    float limit(float x) {
        constexpr float TOP = .95f;
        gain += (1 - gain) * (float)(5 / rate);
        if (std::fabs(x) * gain > TOP) gain = TOP / std::fabs(x);
        return x * gain;
    }
};
