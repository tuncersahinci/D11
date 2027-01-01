#pragma once
#include <cstdint>

// A MIDI byte stream turned into notes, with the sustain pedal, which the engine doesn't know.
template <class Play> class MidiIn {
public:
    explicit MidiIn(Play p) : play(p) {}

    void bytes(const uint8_t* b, int n) { for (int i = 0; i < n; i++) byte(b[i]); }

    void allOff() {
        for (int n = 0; n < 128; n++) { if (down[n] || ringing[n]) play(n, 0.f, false); down[n] = ringing[n] = false; }
        pedal = false; status = have = 0;
    }

private:
    Play play;
    bool down[128] = {}, ringing[128] = {}, pedal = false;
    int status = 0, have = 0;
    uint8_t data[2];

    void byte(uint8_t b) {
        if (b >= 0xF8) return;      // clock and active sensing may come in the middle of a message
        if (b & 0x80) { status = b < 0xF0 ? b : 0; have = 0; return; }
        if (!status) return;
        data[have++] = b;
        int kind = status & 0xF0;
        if (have < (kind == 0xC0 || kind == 0xD0 ? 1 : 2)) return;
        have = 0;
        message(kind, data[0], data[1]);
    }

    void message(int kind, int a, int b) {
        if (kind == 0x90 && b) { down[a] = true; ringing[a] = false; play(a, b / 127.f, true); }
        else if (kind == 0x90 || kind == 0x80) {
            if (!down[a]) return;
            down[a] = false;
            if (pedal) ringing[a] = true; else play(a, 0.f, false);
        } else if (kind == 0xB0 && a == 64) {
            pedal = b >= 64;
            if (!pedal) for (int n = 0; n < 128; n++) if (ringing[n]) { ringing[n] = false; play(n, 0.f, false); }
        } else if (kind == 0xB0 && (a == 120 || a == 123)) allOff();
    }
};
