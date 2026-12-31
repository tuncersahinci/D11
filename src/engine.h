// The sound: two chip oscillators, bells, drums and an echo.
#pragma once
#include <cmath>
#include <cstring>
#include <algorithm>
#include <vector>

enum Param { P_PRESET, P_KIND, P_WAVEA, P_DECA, P_SUSA, P_WAVEB, P_PITCH, P_LEVB, P_DECB, P_SUSB, P_ATT, P_REL, P_VIB, P_LEGATO, P_SLIDE,
    P_LOW, P_METAL, P_RING, P_KICK, P_SNARE, P_HAT, P_CRASH, P_ETIME, P_EREP, P_VELO, P_OUT, P_COUNT };
enum Kind { CHIP, BELL, DRUMS };

struct Range { const char* name; float lo, hi; int steps; float skew; const char* unit; float def; };   // skew: value = lo + (hi-lo) * n^skew
static const Range RANGES[P_COUNT] = {
    {"Preset", 0, 1, 1, 1, "", 0}, {"Kind", 0, 2, 2, 1, "", 0},
    {"Wave A", 0, 3, 3, 1, "", 1}, {"Decay A", 5, 2000, 0, 3, "ms", 200}, {"Sustain A", 0, 100, 0, 1, "%", 50},
    {"Wave B", 0, 3, 3, 1, "", 2}, {"Pitch B", -24, 24, 0, 1, "st", 0}, {"Level B", 0, 100, 0, 1, "%", 0}, {"Decay B", 5, 2000, 0, 3, "ms", 100}, {"Sustain B", 0, 100, 0, 1, "%", 30},
    {"Attack", .5f, 500, 0, 3, "ms", 3}, {"Release", 1, 1000, 0, 3, "ms", 30}, {"Vibrato", 0, 5, 0, 1, "%", 0}, {"Legato", 0, 1, 1, 1, "", 0}, {"Slide", 0, 300, 0, 2, "ms", 25},
    {"Low octave", 0, 150, 0, 1, "%", 70}, {"Metal", 0, 100, 0, 1, "%", 25}, {"Ring", 20, 400, 0, 1, "%", 100},
    {"Kick", 0, 100, 0, 1, "%", 42}, {"Snare", 0, 100, 0, 1, "%", 20}, {"Hat", 0, 100, 0, 1, "%", 8}, {"Crash", 0, 100, 0, 1, "%", 20},
    {"Echo time", .125f, 4, 31, 1, "beats", .75f}, {"Echo repeat", 0, 90, 0, 1, "%", 0}, {"Touch", 0, 100, 0, 1, "%", 50}, {"Output", -60, 6, 0, 1, "dB", -12}};
inline float toPlain(int i, double n) {
    const Range& r = RANGES[i]; n = std::min(1., std::max(0., n));
    if (r.steps) return r.lo + (r.hi - r.lo) * (float)std::floor(std::min((double)r.steps, n * (r.steps + 1))) / r.steps;
    return r.lo + (r.hi - r.lo) * (float)std::pow(n, r.skew);
}
inline double toNorm(int i, float v) {
    const Range& r = RANGES[i]; double n = std::min(1., std::max(0., (double)(v - r.lo) / (r.hi - r.lo)));
    return r.steps ? std::round(n * r.steps) / r.steps : std::pow(n, 1. / r.skew);
}

class Engine {
public:
    void prepare(double sr) { srate = sr; echoLen = (int)(sr * 8); echoL.assign(echoLen, 0); reset(); }
    void reset() {
        memset(v, 0, sizeof v); memset(bells, 0, sizeof bells); nheld = 0; order = 0; std::fill(echoL.begin(), echoL.end(), 0.f); w = 0;
        tk = ts = th = tc = 100; quiet = 0;
    }
    void set(const float* p) {      // plain values, before every block
        if ((int)p[P_KIND] != kind || (p[P_LEGATO] > .5f) != legato) { kind = (int)p[P_KIND]; legato = p[P_LEGATO] > .5f; memset(v, 0, sizeof v); memset(bells, 0, sizeof bells); nheld = 0; }
        wa = (int)p[P_WAVEA]; da = p[P_DECA] / 1000; sa = p[P_SUSA] / 100; wb = (int)p[P_WAVEB]; tune = p[P_PITCH]; lb = p[P_LEVB] / 100; db = p[P_DECB] / 1000; sb = p[P_SUSB] / 100;
        att = p[P_ATT] / 1000; rel = p[P_REL] / 1000; vib = p[P_VIB] / 100; glide = std::max(p[P_SLIDE] / 1000, .0001f); sens = p[P_VELO] / 100;
        low = p[P_LOW] / 100; metal = p[P_METAL] / 25; ring = 100 / p[P_RING];
        for (int i = 0; i < 4; i++) drum[i] = p[P_KICK + i] / 100;
        gain = std::pow(10.f, p[P_OUT] / 20); etime = p[P_ETIME]; erep = p[P_EREP] / 100;
    }
    void tempo(double bpm) { k = std::min(echoLen / 2 - 2, std::max(1, (int)(etime * 60 / std::max(bpm, 20.) * srate))); }
    void on(int n, float vel, int ch = 0) {
        quiet = 0;
        if (kind == DRUMS) {
            if (n == 36 || n == 35 || n == 60) tk = 0, vk = vel;
            if (n == 38 || n == 40 || n == 62) ts = 0, vs = vel, cs = 0;
            if (n == 42 || n == 44 || n == 46) th = 0, vh = vel;
            if (n == 49 || n == 57) tc = 0, vc = vel, cc = 0;
        } else if (kind == BELL) {
            Bell* b = bells; for (Bell& q : bells) if (b->on && (!q.on || q.age > b->age)) b = &q;
            *b = {true, 440 * std::pow(2., (n - 69) / 12.), 0, 1 - sens * (1 - vel)};
        } else if (legato && !ch) {
            if (nheld < 100) held[nheld++] = n;
            v[0].on && v[0].gate ? slide(v[0], n) : start(v[0], n, vel);
        } else {
            Voice* b = &v[1]; for (int i = 1; i < NV; i++) if (b->on && (!v[i].on || v[i].order < b->order)) b = &v[i];
            start(*b, n, vel);
        }
    }
    void off(int n, int ch = 0) {
        if (kind != CHIP) return;
        if (legato && !ch) {
            int j = 0; for (int i = 0; i < nheld; i++) if (held[i] != n) held[j++] = held[i];
            nheld = j; if (v[0].on && v[0].gate && v[0].note == n) { if (nheld) slide(v[0], held[nheld - 1]); else v[0].gate = false; }
        } else for (int i = 1; i < NV; i++) if (v[i].on && v[i].gate && v[i].note == n) v[i].gate = false;
    }
    void allOff() { for (Voice& q : v) q.gate = false; nheld = 0; }
    bool silent() const { return quiet > echoLen; }
    float next() {
        double x = kind == CHIP ? chip() : kind == BELL ? bell() : drums(); x *= gain;
        echoL[w] = (float)x; int a = w - k, b = w - 2 * k; if (a < 0) a += echoLen; if (b < 0) b += echoLen;
        double y = x + erep * echoL[a] + erep * erep * echoL[b]; if (++w >= echoLen) w = 0;
        quiet = std::fabs(y) < 1e-6 ? quiet + 1 : 0; return (float)y;
    }
private:
    static constexpr int NV = 32; static constexpr double PI2 = 6.283185307179586;
    struct Voice { bool on, gate; int note; double age, rel, vel, pa, pb; int prev; double baseA, peakA, baseB, peakB; long long order; double envA, envB; } v[NV];
    struct Bell { bool on; double hz, age, vel; } bells[24];
    int held[101], nheld = 0, kind = 0, wa = 0, wb = 0, w = 0, echoLen = 1, k = 1; long long order = 0; bool legato = false; double srate = 44100;
    float da, sa, tune, lb, db, sb, att, rel, vib, glide, sens, low, metal, ring, drum[4], gain = 0, etime = 1, erep = 0;
    double tk, ts, th, tc, vk = 0, vs = 0, vh = 0, vc = 0, cs = 0, cc = 0, ns = 0, nc = 0, oh = 0; std::vector<float> echoL; int quiet = 0; unsigned seed = 11;

    static double saw(double p, double dt) {
        double x = p - std::floor(p), y = 2 * x - 1, u;
        if (x < dt) u = x / dt, y -= 2 * u - u * u - 1; else if (x > 1 - dt) u = (x - 1) / dt, y -= u * u + 2 * u + 1;
        return y;
    }
    static double osc(int w, double p, double dt) {
        if (w == 3) { double x = p - std::floor(p); return std::floor((4 * std::fabs(x - .5) - 1) * 7.5 + .5) / 7.5; }
        return .5 * (saw(p, dt) - saw(p + (w == 0 ? .125 : w == 1 ? .25 : .5), dt));
    }
    static double hz(double n) { return 440 * std::pow(2., (n - 69) / 12); }
    void start(Voice& q, int n, float vel) { q = Voice{true, true, n, 0, 0, 1 - sens * (1 - vel), 0, 0, n, 0, 1, 0, 1, ++order, 0, 0}; }
    void slide(Voice& q, int n) {
        q.prev = q.note; q.note = n; q.age = 0; q.order = ++order;
        q.baseA = q.envA; q.peakA = q.envA + .5 * (1 - q.envA); q.baseB = q.envB; q.peakB = q.envB + .5 * (1 - q.envB);
    }
    double chip() {
        double out = 0;
        for (Voice& q : v) if (q.on) {
            double t = q.age / srate, atk = std::min(t / att, 1.);
            q.envA = q.baseA + (sa + (q.peakA - sa) * std::exp(-t / da) - q.baseA) * atk;
            q.envB = q.baseB + (sb + (q.peakB - sb) * std::exp(-t / db) - q.baseB) * atk;
            double wob = 1 + vib * std::sin(PI2 * 6 * t) * std::max(0., std::min(1., (t - .12) / .1));
            double n = q.note + (q.prev - q.note) * std::max(0., 1 - t / glide), fa = hz(n) * wob / srate, fb = hz(n + tune) * wob / srate;
            q.pa += fa; q.pb += fb;
            double x = osc(wa, q.pa, fa) * q.envA; if (lb > 0) x += osc(wb, q.pb, fb) * q.envB * lb;
            double r = 1; if (!q.gate) { q.rel += 1; r = 1 - q.rel / srate / rel; if (r <= 0) r = 0, q.on = false; }
            out += x * r * q.vel; q.age += 1;
        }
        return out;
    }
    double bell() {
        double out = 0;
        for (Bell& b : bells) if (b.on) {
            double t = b.age / srate, a = PI2 * b.hz * t, q = t * ring, x = .8 * std::sin(a) * std::exp(-q * 5) + low * std::sin(a * .5) * std::exp(-q * 4);
            if (b.hz * 2.76 < srate * .5) x += .25 * metal * std::sin(a * 2.76) * std::exp(-q * 11);
            if (b.hz * 5.4 < srate * .5) x += .1 * metal * std::sin(a * 5.4) * std::exp(-q * 20);
            out += x * std::min(t / .002, 1.) * b.vel; b.age += 1; if (q > 2) b.on = false;
        }
        return out;
    }
    double bit() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed & 0x10000 ? 1 : -1; }
    double drums() {
        double out = 0, dt = 1 / srate;
        if (tk < .17) { out += std::sin(PI2 * (48 * tk + 150 / 28. * (1 - std::exp(-28 * tk)))) * std::exp(-tk * 16) * 1.2 * vk * drum[0]; tk += dt; }
        if (ts < .15) { if (cs <= 0) ns = bit(), cs += 3 / 44100.; cs -= dt; out += (ns * std::exp(-ts * 24) * .75 + std::sin(PI2 * 190 * ts) * std::exp(-ts * 30) * .6) * vs * drum[1]; ts += dt; }
        if (th < .04) { double nh = bit(); out += (nh - oh) * .5 * std::exp(-th * 110) * vh * drum[2]; oh = nh; th += dt; }
        if (tc < 1.2) { if (cc <= 0) nc = bit(), cc += 2 / 44100.; cc -= dt; out += nc * std::exp(-tc * 4) * .6 * vc * drum[3]; tc += dt; }
        return out;
    }
};
