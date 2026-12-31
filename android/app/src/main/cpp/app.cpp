#include <jni.h>
#include <oboe/Oboe.h>
#include <memory>
#include <mutex>
#include <sstream>
#include "panel.h"

static std::string folder;
std::string keyName(int) { return ""; }
FILE* openFile(const char* name, bool write) { std::string p = folder + "/" + name; return write ? fopen((p + ".new").c_str(), "w") : fopen(p.c_str(), "r"); }
void keepFile(const char* name) { std::string p = folder + "/" + name; rename((p + ".new").c_str(), p.c_str()); }

class Audio : public oboe::AudioStreamDataCallback, public oboe::AudioStreamErrorCallback {
public:
    Rig& S; std::atomic<float> load{0};
    explicit Audio(Rig& s) : S(s) {}

    void start() { std::lock_guard l(lock); wanted = true; open(); }
    void stop() { std::lock_guard l(lock); wanted = false; if (stream) { stream->stop(); stream->close(); stream.reset(); } S.silence(); }
    int rate() { std::lock_guard l(lock); return stream ? stream->getSampleRate() : 0; }
    std::string describe() {
        std::lock_guard l(lock); if (!stream) return "no stream";
        auto late = stream->calculateLatencyMillis(); auto x = stream->getXRunCount(); char b[200];
        snprintf(b, sizeof b, "peak=%.3f load=%.2f rate=%d burst=%d buffer=%d latency=%.1fms xruns=%d lowlatency=%d exclusive=%d mmap=%d", S.peak.exchange(0), load.exchange(0), stream->getSampleRate(), stream->getFramesPerBurst(),
            stream->getBufferSizeInFrames(), late ? late.value() : -1., x ? x.value() : -1, stream->getPerformanceMode() == oboe::PerformanceMode::LowLatency, stream->getSharingMode() == oboe::SharingMode::Exclusive, oboe::OboeExtensions::isMMapUsed(stream.get()));
        return b;
    }

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream* s, void* data, int32_t n) override {
        auto t = std::chrono::steady_clock::now(); S.render(static_cast<float*>(data), n);
        std::chrono::duration<float> took = std::chrono::steady_clock::now() - t; load = std::max(load.load(), took.count() * s->getSampleRate() / n);
        tuner->tune(); return oboe::DataCallbackResult::Continue;
    }
    void onErrorAfterClose(oboe::AudioStream*, oboe::Result) override { std::lock_guard l(lock); stream.reset(); if (wanted) open(); }      // headphones went in or out

private:
    std::mutex lock; std::shared_ptr<oboe::AudioStream> stream; std::unique_ptr<oboe::LatencyTuner> tuner; bool wanted = false;
    void open() {
        if (stream) return;
        oboe::AudioStreamBuilder b;
        b.setPerformanceMode(oboe::PerformanceMode::LowLatency)->setSharingMode(oboe::SharingMode::Exclusive)->setFormat(oboe::AudioFormat::Float)->setFormatConversionAllowed(true)->setSampleRate(48000)
            ->setSampleRateConversionQuality(oboe::SampleRateConversionQuality::Medium)->setChannelCount(2)->setChannelConversionAllowed(true)->setUsage(oboe::Usage::Game)->setContentType(oboe::ContentType::Music)->setDataCallback(this)->setErrorCallback(this);
        if (b.openStream(stream) != oboe::Result::OK) { stream.reset(); return; }
        S.prepare(stream->getSampleRate()); tuner = std::make_unique<oboe::LatencyTuner>(*stream);
        stream->setPerformanceHintEnabled(true); stream->requestStart();
    }
};

struct App {
    Rig sound; Audio audio{sound}; Face face{sound.core}; Panel panel{face}; Bar bar{sound, face};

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
};
static App* app;

#define JNI(type, name, ...) extern "C" JNIEXPORT type JNICALL Java_synth_dd11_Synth_##name(JNIEnv* env, jobject __VA_OPT__(,) __VA_ARGS__)
static std::string str(JNIEnv* env, jstring s) { const char* c = env->GetStringUTFChars(s, nullptr); std::string r = c; env->ReleaseStringUTFChars(s, c); return r; }
template <class F> static int paint(JNIEnv* env, jintArray a, F draw) { auto* p = static_cast<uint32_t*>(env->GetPrimitiveArrayCritical(a, nullptr)); int h = draw(p); env->ReleasePrimitiveArrayCritical(a, p, 0); return h; }

JNI(void, init, jstring files, jstring state) { if (app) return; folder = str(env, files); app = new App; app->restore(str(env, state)); }
JNI(jstring, state) { return env->NewStringUTF(app->save().c_str()); }
JNI(void, start) { app->audio.start(); }
JNI(void, stop) { app->audio.stop(); }
JNI(void, note, jint n, jfloat vel, jboolean on) { app->sound.play(n, vel, on); }
JNI(void, midi, jbyteArray a, jint at, jint count) {
    uint8_t b[256];
    while (count > 0) { int n = std::min<int>(count, sizeof b); env->GetByteArrayRegion(a, at, n, reinterpret_cast<jbyte*>(b)); app->sound.midi(b, n); at += n; count -= n; }
}
JNI(void, midiOff) { app->sound.midiOff(); }
JNI(void, status, jstring s, jboolean connected, jboolean news) { app->bar.news = news; app->bar.status = str(env, s); app->bar.connected = connected; }
JNI(void, roomy, jboolean on) { app->panel.roomy = on; }
JNI(jint, drawPanel, jintArray out) { return paint(env, out, [&](uint32_t* p) { return app->panel.draw(p); }); }
JNI(jint, drawBar, jintArray out, jint w) { return paint(env, out, [&](uint32_t* p) { return app->bar.draw(p, w); }); }
JNI(void, down, jint x, jint y) { app->panel.down(x, y); }
JNI(void, move, jint x, jint y) { app->panel.move(x, y); }
JNI(void, up) { app->panel.up(); }
JNI(void, scroll, jint rows) { app->face.wheel(110, 60, -rows); }
JNI(jint, barDown, jint x, jint y) { return app->bar.down(x, y); }
JNI(void, barMove, jint x) { app->bar.move(x); }
JNI(void, barHold) { app->bar.hold(); }
JNI(void, barUp) { app->bar.up(); }
JNI(jint, octave) { return app->sound.core.S.octave; }
JNI(void, setOctave, jint o) { app->face.scr.setOctave(o); }
JNI(jboolean, drums) { return app->sound.drums(); }
JNI(jboolean, lit, jint n) { return app->sound.lit(n); }
JNI(jint, played) { return app->sound.played; }
JNI(jboolean, record, jstring path) { return app->audio.rate() && app->sound.recorder.start(str(env, path)); }
JNI(void, recordStop) { app->sound.recorder.stop(); }
JNI(jboolean, recording) { return app->sound.recorder.on; }
JNI(jint, rate) { return app->audio.rate(); }
JNI(jstring, describe) { return env->NewStringUTF(app->audio.describe().c_str()); }
