#include <cassert>
#include "../panel.h"

std::string keyName(int) { return ""; }
FILE* openFile(const char*, bool) { return nullptr; }
void keepFile(const char*) {}

static int bad = 0;
static void check(bool ok, const char* what) { printf("%s %s\n", ok ? "ok " : "BAD", what); bad += !ok; }
static std::vector<float> run(Rig& s, double seconds, int block = 256) {
    std::vector<float> all, b(2 * block); for (int n = (int)(seconds * 48000); n > 0; n -= block) { s.render(b.data(), block); for (int i = 0; i < block; i++) all.push_back(b[2 * i]); } return all;
}
static float top(const std::vector<float>& v) { float t = 0; for (float x : v) t = std::max(t, std::fabs(x)); return t; }

int main() {
    auto* s = new Rig; s->prepare(48000); s->core.S.p[P_EREP] = 0;
    check(top(run(*s, .2)) == 0, "silent at first");
    s->play(60, .8f, true); check(top(run(*s, .2)) > .05f, "a note sounds"); check(s->lit(60), "its key is lit");
    s->play(60, 0, false); run(*s, 1.5); check(top(run(*s, .2)) < .001f, "and ends"); check(!s->lit(60), "its key is dark again");

    s->core.S.p[P_OUT] = 0; for (int n = 40; n < 80; n++) s->play(n, 1, true);
    auto loud = run(*s, 1); check(top(loud) <= .9501f && top(loud) > .8f, "40 loud notes stay below the limit");
    for (int n = 40; n < 80; n++) s->play(n, 0, false); run(*s, 1.5); s->core.S.p[P_OUT] = -12;

    Engine plain; plain.prepare(48000); auto* t = new Rig; t->prepare(48000); float p[P_COUNT]; for (int i = 0; i < P_COUNT; i++) p[i] = t->core.S.p[i];
    plain.set(p); plain.tempo(120); plain.on(60, .8f); t->play(60, .8f, true); auto mine = run(*t, .5); bool same = true; for (float x : mine) same &= x == plain.next(); check(same, "one note is exactly what the original engine makes");

    auto strike = [](uint8_t v, bool piano) { auto* r = new Rig; r->prepare(48000); r->core.S.p[P_EREP] = 0; r->piano = piano; uint8_t m[] = {0x90, 60, v}; r->midi(m, 3); return top(run(*r, .2)); };
    printf("    touch 20/64/127: %.3f %.3f %.3f, with a piano %.3f %.3f %.3f\n", strike(20, false), strike(64, false), strike(127, false), strike(20, true), strike(64, true), strike(127, true));
    check(strike(20, true) < .25f * strike(127, true) && strike(64, true) < .6f * strike(127, true), "a piano plays from soft to loud"); check(strike(127, true) == strike(127, false), "and as loud as ever");

    for (int mode = Arp::UP; mode < Arp::MODES; mode++) {
        auto* a = new Rig; a->prepare(48000); a->arp.mode = mode; for (int n : {60, 64, 67}) a->play(n, 1, true);
        std::string order; int steps = 0, last = -1; float b[128];
        for (int i = 0; i < 48000 * 2 / 64; i++) { a->render(b, 64); int now = -1; for (int n : {60, 64, 67}) if (a->core.S.keys[n]) now = n; if (now != last) { steps++; last = now; if (order.size() < 12) order += now == 60 ? 'C' : now == 64 ? 'E' : now == 67 ? 'G' : '-'; } }
        printf("    mode %d: %d changes in 2 s, %s\n", mode, steps, order.c_str());
        if (mode == Arp::UP) check(steps == 16 && order == "CEGCEGCEGCEG", "up: 8 notes a second at 120 BPM");
        if (mode == Arp::DOWN) check(order == "GECGECGECGEC", "down"); if (mode == Arp::BOTH) check(order == "CEGECEGECEGE", "both"); if (mode == Arp::CHIP) check(steps == 64, "chip: 32 a second");
        for (int n : {60, 64, 67}) a->play(n, 0, false); run(*a, 2); check(top(run(*a, .2)) < .02f && !a->lit(60) && !a->lit(64) && !a->lit(67), "stops when the keys are let go");
        a->play(60, 1, true); run(*a, .3); a->arp.mode = Arp::OFF; run(*a, 2); check(top(run(*a, .2)) < .02f, "nothing hangs when it is switched off");
        a->play(62, 1, true); a->play(60, 0, false); run(*a, .1); a->arp.mode = mode; run(*a, .1); a->play(62, 0, false); run(*a, 2); check(top(run(*a, .2)) < .02f, "nor when it is switched on");
    }

    auto* l = new Rig; l->prepare(48000); l->core.S.p[P_EREP] = 0; l->looper.tap(); l->play(60, 1, true); run(*l, .5); l->play(60, 0, false); run(*l, .5); l->looper.tap(); run(*l, .02); check(l->looper.state == Looper::PLAYING, "a loop plays");
    auto one = run(*l, 1.024), two = run(*l, 1.024); check(top(one) > .05f && top(two) > .05f, "again and again");
    l->looper.tap(); l->play(72, 1, true); run(*l, .3); l->play(72, 0, false); run(*l, .7); l->looper.tap(); run(*l, 1); float before = top(run(*l, 1.1)); check(before > top(one) * 1.2f, "with more on top");
    l->looper.clear(); run(*l, .5); check(top(run(*l, .3)) == 0 && l->looper.state == Looper::EMPTY, "until it is cleared");
    auto* g = new Rig; g->prepare(48000); g->arp.mode = Arp::UP; g->core.S.p[P_EREP] = 0; for (int k : {60, 64}) g->play(k, 1, true); g->looper.tap(); run(*g, 1.3, 64); g->looper.tap(); run(*g, .1, 64);
    check(g->looper.state == Looper::FIRST, "with the arpeggiator a loop waits for the beat"); run(*g, .15, 64); check(g->looper.state == Looper::PLAYING, "and ends on it"); float a0 = g->looper.progress; run(*g, 1.5, 64); check(std::fabs(g->looper.progress - a0) < .002f, "three beats long");
    for (double late : {1.04, .97}) { auto* b = new Rig; b->prepare(48000); b->arp.mode = Arp::UP; b->looper.tap(); run(*b, late, 64); b->looper.tap(); run(*b, .1, 64); float s0 = b->looper.progress; check(std::fabs(s0 - (late + .1 - 1)) < .01, "in time with the arpeggio"); float s = b->looper.progress; run(*b, 1, 64); check(b->looper.state == Looper::PLAYING && std::fabs(b->looper.progress - s) < .002f, "a tap a bit early or late still means that beat"); }
    auto* d = new Rig; d->prepare(48000); d->arp.mode = Arp::UP; int kit = 0; while ((int)PRESETS[kit].v[0] != DRUMS) kit++; d->core.S.load(kit); d->core.S.p[P_EREP] = 0; d->play(36, 1, true); check(top(run(*d, .1)) > .05f, "a drum sounds with the arpeggiator on"); run(*d, .3); check(top(run(*d, 1)) < .001f, "once");

    uint8_t pedal[] = {0xB0, 64, 127, 0x90, 60, 100, 60, 0}, up[] = {0xB0, 64, 0}; auto* q = new Rig; q->prepare(48000); q->arp.mode = Arp::UP; q->midi(pedal, sizeof pedal); run(*q, 1); check(top(run(*q, .3)) > .03f, "the pedal keeps the arpeggio going");
    q->midi(up, sizeof up); run(*q, 2); check(top(run(*q, .2)) < .02f, "until it is lifted");

    auto* r = new Rig; r->prepare(48000); r->recorder.start("build/take.pcm"); r->play(60, 1, true);
    for (int i = 0; i < 20; i++) { run(*r, .05); std::this_thread::sleep_for(std::chrono::milliseconds(25)); } long want = r->recorder.frames; r->recorder.stop();
    FILE* f = fopen("build/take.pcm", "rb"); fseek(f, 0, SEEK_END); check(ftell(f) == 2 * want && want >= 48000, "a recording has every sample"); fclose(f);
    auto clicks = [](const std::vector<float>& v) { int n = 0, quiet = 9999; for (float x : v) if (std::fabs(x) > .01f) { n += quiet > 2000; quiet = 0; } else quiet++; return n; };
    auto* m = new Rig; m->prepare(48000); m->metronome.on = true; m->recorder.start("build/click.pcm"); check(clicks(run(*m, 1.9)) == 4, "the metronome clicks on every beat"); m->recorder.stop(); m->metronome.on = false; run(*m, .2); check(top(run(*m, 1)) == 0, "until it is switched off");
    { FILE* q = fopen("build/click.pcm", "rb"); int16_t s; int loud = 0; while (fread(&s, 2, 1, q)) loud |= s; fclose(q); check(!loud, "and is not in a recording"); }
    auto* k = new Rig; k->prepare(48000); k->core.S.p[P_EREP] = 0; k->metronome.countIn = true; k->tapLoop(); int counted = clicks(run(*k, 1.98, 64)); check(counted == 4 && k->looper.state == Looper::EMPTY, "four clicks before a loop"); run(*k, .04, 64); check(k->looper.state == Looper::FIRST, "then it starts by itself");
    k->play(60, 1, true); run(*k, .3, 64); k->play(60, 0, false); run(*k, 1.66, 64); k->tapLoop(); run(*k, .1, 64); check(k->looper.state == Looper::PLAYING, "and ends on the beat"); float k0 = k->looper.progress; run(*k, 2, 64); check(std::fabs(k->looper.progress - k0) < .002f, "four beats long"); k->clearLoop(); run(*k, 1);
    k->tapLoop(); run(*k, .7); k->tapLoop(); run(*k, 3); check(!k->metronome.counting && k->looper.state == Looper::EMPTY, "a second tap calls the count off");
    auto* j = new Rig; j->prepare(48000); j->metronome.on = true; run(*j, .7, 64); j->tapLoop(); run(*j, 2, 64); j->tapLoop(); auto later = run(*j, 20, 64); check(clicks(later) == 40, "the metronome stays with the loop");

    for (bool settings : {false, true}) for (int w : {480, 240}) for (long seconds : {0L, 599L, 3599L}) {
        auto* v = new Rig; Face face(v->core); Bar bar(*v, face); bar.settings = settings; std::vector<uint32_t> px(w * 78); v->recorder.on = true; v->recorder.frames = seconds * 48000; int h = bar.draw(px.data(), w); v->recorder.on = false;
        int l = w, r = 0, in = 0; for (int i = 0; i < w * h; i++) if ((px[i] & 0xffffff) == Pixels::RED) l = std::min(l, i % w), r = std::max(r, i % w);      // the box
        for (int y = 0; y < h; y++) for (int x : {l + 2, r - 2}) in += y > 4 && y < 20 && (px[y * w + x] & 0xffffff) == Pixels::RED; check(!in && r - l < 64, "the recording time stays in its box");
    }
    puts(bad ? "FAILED" : "all ok"); return bad;
}
