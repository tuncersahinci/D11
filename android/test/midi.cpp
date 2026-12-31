#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
#include "../app/src/main/cpp/midi.h"

static std::string got;
static std::string send(auto& m, std::vector<uint8_t> b) { got.clear(); m.bytes(b.data(), (int)b.size()); return got; }

int main() {
    auto play = [](int n, float v, bool on) { got += (on ? "+" : "-") + std::to_string(n) + (on ? "@" + std::to_string((int)(v * 127 + .5f)) : "") + " "; };
    MidiIn m(play);
    auto is = [&](std::vector<uint8_t> b, const char* want) { auto r = send(m, b); if (r != want) { printf("BAD  want '%s' got '%s'\n", want, r.c_str()); return 1; } return 0; };
    int bad = 0;
    bad += is({0x90, 60, 100}, "+60@100 ");
    bad += is({0x90, 60, 0}, "-60 ");
    bad += is({0x90, 60, 90, 64, 80, 67, 70}, "+60@90 +64@80 +67@70 ");
    bad += is({0x80, 60, 0, 64, 0, 67, 0}, "-60 -64 -67 ");
    bad += is({0x90, 0xFE, 60, 0xF8, 50}, "+60@50 ");
    bad += is({0xB0, 64, 127}, "");
    bad += is({0x80, 60, 0}, "");
    bad += is({0xB0, 64, 0}, "-60 ");
    bad += is({0xB0, 64, 127, 0x90, 60, 50, 60, 0, 60, 70}, "+60@50 +60@70 ");
    bad += is({0xB0, 64, 0}, "");
    bad += is({0x80, 60, 0}, "-60 ");
    bad += is({0xF0, 1, 2, 60, 60, 0xF7, 60, 60}, "");
    bad += is({0xC0, 5, 0xE0, 0, 64, 0xD0, 9}, "");
    bad += is({0x90, 1, 1, 0xB0, 123, 0}, "+1@1 -1 ");
    bad += is({0x90, 62}, "") + is({88}, "+62@88 ");
    puts(bad ? "FAILED" : "ok");
    return bad;
}
