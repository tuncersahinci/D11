#pragma once
#include <sstream>
#include "panel.h"

inline std::string folder;      // for own sounds
inline std::string keyName(int) { return ""; }
inline FILE* openFile(const char* name, bool write) { std::string p = folder + "/" + name; return write ? fopen((p + ".new").c_str(), "w") : fopen(p.c_str(), "r"); }
inline void keepFile(const char* name) { std::string p = folder + "/" + name; rename((p + ".new").c_str(), p.c_str()); }

// Everything of the app but what each system does in its own way.
struct Instrument {
    Rig sound; Face face{sound.core}; Panel panel{face}; Bar bar{sound, face};

    std::string news;      // to show in place of the sound's name, until it is taken away
    void withSettings() { panel.settings = bar.settings = true; }
    int drawPanel(uint32_t* out) {      // about 30 times a second
        static const char* const HINT[] = {"LOOP CLEARED", "LOOPING: END IT WITH A TAP", "IT REPEATS: PLAY ALONG", "ADDING ON TOP OF THE LOOP"};
        int l = sound.looper.state; if (l != loop) { loop = l; hint = 90; } else if (hint) hint--;
        if (sound.metronome.counting) hint = 0;
        bar.gear = !panel.roomy; panel.say = !news.empty() ? news : sound.metronome.counting ? "GET READY" : hint ? HINT[l] : ""; return panel.draw(out);
    }

    std::string save() const {
        std::ostringstream o; const Shared& s = sound.core.S;
        o << 1 << ' ' << s.preset << ' ' << s.octave << ' ' << sound.arp.mode << ' ' << sound.arp.bpm << ' ' << panel.keysOnly; for (auto& p : s.p) o << ' ' << p; o << ' ' << face.scr.ownName; return o.str();
    }
    void restore(const std::string& t) {
        std::istringstream i(t); Shared& s = sound.core.S; int version, preset, octave, mode, bpm; bool keys; float p[P_COUNT]; i >> version >> preset >> octave >> mode >> bpm >> keys; for (auto& v : p) i >> v;
        if (!i || version != 1 || preset < 0 || preset >= N_PRESETS || mode < 0 || mode >= Arp::MODES) return;
        s.load(preset); for (int k = 1; k < P_COUNT; k++) s.p[k] = std::clamp(p[k], RANGES[k].lo, RANGES[k].hi);
        face.scr.setOctave(octave); sound.arp.mode = mode; sound.arp.bpm = std::clamp(bpm, (int)Arp::LOW, (int)Arp::HIGH); panel.keysOnly = keys; face.tick();
        std::string own; i.get(); std::getline(i, own); for (auto& o : face.scr.own) if (o.name == own) face.scr.ownName = own;
    }

private:
    int loop = Looper::EMPTY, hint = 0;
};
