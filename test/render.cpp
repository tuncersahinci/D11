// Plays every preset with the engine alone and writes the samples: render.exe <out.f32>. test/check.py compares them with the plugin and with test/reference.txt.
#include "../src/engine.h"
#include "../src/presets.h"
#include <cstdio>
int main(int, char** a) {
    FILE* f = fopen(a[1], "wb"); Engine e; e.prepare(44100);
    for (int i = 0; i < N_PRESETS; i++) {
        float p[P_COUNT] = {}; for (int k = 0; k < 25; k++) p[k + 1] = PRESETS[i].v[k];
        p[P_EREP] = 0; e.reset(); e.set(p); e.tempo(120);
        const int drums[4] = {36, 38, 42, 49};
        for (int n = 0; n < 44100; n++) {
            if (p[P_KIND] == DRUMS ? n % 11025 == 0 : n == 0) e.on(p[P_KIND] == DRUMS ? drums[n / 11025] : 60, 1);
            if (n == 22050) e.off(60);
            float s = e.next(); fwrite(&s, 4, 1, f);
        }
    }
    fclose(f);
}
