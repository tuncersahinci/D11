// DD11 as a VST3 instrument: sound, settings and window in one object.
#include <cmath>
#include <cstdlib>
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/base/keycodes.h"
#include "core.h"
using namespace Steinberg; using namespace Steinberg::Vst;
static const DECLARE_UID(CLASS_ID, 0xDD11C41B, 0x5A3E4F0D, 0x9B72E6A1, 0x3C8F2D57);

static void wide(TChar* to, const std::string& s, int n = 128) { int i = 0; for (; i < n - 1 && i < (int)s.size(); i++) to[i] = (TChar)(unsigned char)s[i]; to[i] = 0; }

struct View;
class Synth : public IComponent, public IAudioProcessor, public IProcessContextRequirements, public IEditController, public Core {
public:
    IComponentHandler* handler = nullptr; std::atomic<bool> changed{false}; std::string ownName; std::atomic<int> refs{1};

    tresult PLUGIN_API queryInterface(const TUID id, void** o) override {
        auto is = [&](const TUID& q) { return FUnknownPrivate::iidEqual(id, q); }; *o = nullptr;
        if (is(FUnknown_iid) || is(IPluginBase_iid) || is(IComponent_iid)) *o = static_cast<IComponent*>(this);
        else if (is(IAudioProcessor_iid)) *o = static_cast<IAudioProcessor*>(this);
        else if (is(IProcessContextRequirements_iid)) *o = static_cast<IProcessContextRequirements*>(this);
        else if (is(IEditController_iid)) *o = static_cast<IEditController*>(this);
        else return kNoInterface;
        refs++; return kResultOk;
    }
    uint32 PLUGIN_API addRef() override { return ++refs; }
    uint32 PLUGIN_API release() override { int r = --refs; if (!r) delete this; return r; }
    virtual ~Synth() { if (handler) handler->release(); }
    tresult PLUGIN_API initialize(FUnknown*) override { return kResultOk; }
    tresult PLUGIN_API terminate() override { if (handler) handler->release(); handler = nullptr; return kResultOk; }

    // ---- component ----
    tresult PLUGIN_API getControllerClassId(TUID) override { return kNotImplemented; }
    tresult PLUGIN_API setIoMode(IoMode) override { return kNotImplemented; }
    int32 PLUGIN_API getBusCount(MediaType m, BusDirection d) override { return m == kAudio ? d == kOutput : d == kInput; }
    tresult PLUGIN_API getBusInfo(MediaType m, BusDirection d, int32 i, BusInfo& b) override {
        if (i || !getBusCount(m, d)) return kInvalidArgument;
        b.mediaType = m; b.direction = d; b.channelCount = m == kAudio ? 2 : 16; wide(b.name, m == kAudio ? "Stereo Out" : "Notes"); b.busType = kMain; b.flags = BusInfo::kDefaultActive; return kResultOk;
    }
    tresult PLUGIN_API getRoutingInfo(RoutingInfo&, RoutingInfo&) override { return kNotImplemented; }
    tresult PLUGIN_API activateBus(MediaType m, BusDirection d, int32 i, TBool) override { return !i && getBusCount(m, d) ? kResultOk : kInvalidArgument; }
    tresult PLUGIN_API setActive(TBool on) override { if (on) E.prepare(rate); for (auto& k : S.keys) k = false; return kResultOk; }
    struct State { char magic[4]; int32 version, count, preset; char own[32]; float v[25]; };
    tresult PLUGIN_API setState(IBStream* s) override {
        State q = {}; int32 got = 0; if (!s || s->read(&q, sizeof q, &got) != kResultOk || got != sizeof q || memcmp(q.magic, "DD11", 4) || q.version != 1 || q.count != 25) return kResultFalse;
        if (q.preset >= 0 && q.preset < N_PRESETS) S.preset = q.preset, S.p[P_PRESET] = (float)q.preset;
        for (int i = 0; i < 25; i++) if (std::isfinite(q.v[i])) S.p[i + 1] = std::min(RANGES[i + 1].hi, std::max(RANGES[i + 1].lo, q.v[i]));
        q.own[31] = 0; ownName = q.own; ownNew = true; S.foreign++; return kResultOk;
    }
    tresult PLUGIN_API getState(IBStream* s) override {
        State q = {{'D', 'D', '1', '1'}, 1, 25, S.preset, {}, {}}; strncpy(q.own, ownName.c_str(), 31); for (int i = 0; i < 25; i++) q.v[i] = S.p[i + 1];
        return s ? s->write(&q, sizeof q, nullptr) : kInvalidArgument;
    }
    std::atomic<bool> ownNew{false};

    // ---- sound ----
    double rate = 44100;
    tresult PLUGIN_API setBusArrangements(SpeakerArrangement*, int32 ni, SpeakerArrangement* o, int32 no) override { return ni == 0 && no == 1 && o[0] == SpeakerArr::kStereo ? kResultTrue : kResultFalse; }
    tresult PLUGIN_API getBusArrangement(BusDirection d, int32 i, SpeakerArrangement& a) override { if (d != kOutput || i) return kInvalidArgument; a = SpeakerArr::kStereo; return kResultOk; }
    tresult PLUGIN_API canProcessSampleSize(int32 s) override { return s == kSample32 ? kResultTrue : kResultFalse; }
    uint32 PLUGIN_API getLatencySamples() override { return 0; }
    tresult PLUGIN_API setupProcessing(ProcessSetup& s) override { rate = s.sampleRate; return s.symbolicSampleSize == kSample32 ? kResultOk : kResultFalse; }
    tresult PLUGIN_API setProcessing(TBool on) override { if (!on) { E.allOff(); for (auto& k : S.keys) k = false; } return kResultOk; }
    uint32 PLUGIN_API getTailSamples() override { return (uint32)(rate * 8); }
    uint32 PLUGIN_API getProcessContextRequirements() override { return kNeedTempo; }
    tresult PLUGIN_API process(ProcessData& d) override {
        if (d.inputParameterChanges) for (int32 i = 0, n = d.inputParameterChanges->getParameterCount(); i < n; i++)
            if (IParamValueQueue* q = d.inputParameterChanges->getParameterData(i)) { int32 at; ParamValue v; int32 c = q->getPointCount(); if (c > 0 && q->getPoint(c - 1, at, v) == kResultOk) apply(q->getParameterId(), v); }
        double bpm = 120; if (auto* c = d.processContext) { if (c->state & ProcessContext::kTempoValid) bpm = c->tempo; }
        begin(bpm);
        int32 ne = d.inputEvents ? d.inputEvents->getEventCount() : 0, e = 0; float* L = nullptr; float* R = nullptr; Event ev;
        if (d.numOutputs > 0 && d.outputs[0].channelBuffers32) { if (d.outputs[0].numChannels > 0) L = d.outputs[0].channelBuffers32[0]; if (d.outputs[0].numChannels > 1) R = d.outputs[0].channelBuffers32[1]; }
        auto events = [&](int32 until) { for (; e < ne; e++) { if (d.inputEvents->getEvent(e, ev) != kResultOk) continue; if (ev.sampleOffset > until) break;
            if (ev.type == Event::kNoteOnEvent) note(ev.noteOn.pitch, ev.noteOn.velocity, true, ev.noteOn.channel); else if (ev.type == Event::kNoteOffEvent) note(ev.noteOff.pitch, 0, false, ev.noteOff.channel); } };
        bool quiet = E.silent() && !ne; unsigned wp = S.waveAt;
        for (int32 i = 0; i < d.numSamples; i++) { if (e < ne) events(i); float x = quiet ? 0 : E.next(); S.wave[wp++ & 4095].store(x, std::memory_order_relaxed); if (L) L[i] = x; if (R) R[i] = x; }
        S.waveAt = wp; events(1 << 30); if (d.numOutputs > 0) d.outputs[0].silenceFlags = quiet ? 3 : 0; return kResultOk;
    }

    // ---- settings ----
    void apply(ParamID id, double n) {
        if (id == P_PRESET) { int i = (int)std::min(N_PRESETS - 1., n * N_PRESETS); if (i != S.preset) { S.load(i); changed = true; S.foreign++; } }
        else if (id < P_COUNT) S.p[id] = toPlain(id, n);
    }
    tresult PLUGIN_API setComponentState(IBStream*) override { return kResultOk; }
    int32 PLUGIN_API getParameterCount() override { return P_COUNT; }
    tresult PLUGIN_API getParameterInfo(int32 i, ParameterInfo& q) override {
        if (i < 0 || i >= P_COUNT) return kInvalidArgument; q = {}; q.id = i; wide(q.title, RANGES[i].name); wide(q.shortTitle, RANGES[i].name); wide(q.units, RANGES[i].unit);
        q.stepCount = i == P_PRESET ? N_PRESETS - 1 : RANGES[i].steps; q.defaultNormalizedValue = i == P_PRESET ? 0 : toNorm(i, PRESETS[0].v[i - 1]); q.flags = ParameterInfo::kCanAutomate | (q.stepCount ? ParameterInfo::kIsList : 0); return kResultOk;
    }
    tresult PLUGIN_API getParamStringByValue(ParamID id, ParamValue n, String128 s) override {
        static const char* WV[] = {"Thin pulse", "Pulse", "Square", "Triangle"}; static const char* KD[] = {"Chip", "Bell", "Drums"}; if (id >= P_COUNT) return kInvalidArgument; char b[64]; float v = toPlain(id, n);
        if (id == P_PRESET) { const Preset& p = PRESETS[(int)std::min(N_PRESETS - 1., n * N_PRESETS)]; wide(s, std::string(TABS[p.tab]) + ": " + p.name); return kResultOk; }
        if (id == P_WAVEA || id == P_WAVEB) { wide(s, WV[(int)v]); return kResultOk; } if (id == P_KIND) { wide(s, KD[(int)v]); return kResultOk; } if (id == P_LEGATO) { wide(s, v > .5 ? "On" : "Off"); return kResultOk; }
        snprintf(b, sizeof b, "%.4g", v); wide(s, b); return kResultOk;
    }
    tresult PLUGIN_API getParamValueByString(ParamID id, TChar* s, ParamValue& n) override { if (id >= P_COUNT || id == P_PRESET) return kResultFalse; char b[64]; int i = 0; for (; s[i] && i < 63; i++) b[i] = (char)s[i]; b[i] = 0; char* end; double v = strtod(b, &end); if (end == b) return kResultFalse; n = toNorm(id, (float)v); return kResultOk; }
    ParamValue PLUGIN_API normalizedParamToPlain(ParamID id, ParamValue n) override { return id == P_PRESET ? std::floor(std::min(N_PRESETS - 1., n * N_PRESETS)) : id < P_COUNT ? toPlain(id, n) : 0; }
    ParamValue PLUGIN_API plainParamToNormalized(ParamID id, ParamValue v) override { return id == P_PRESET ? v / (N_PRESETS - 1) : id < P_COUNT ? toNorm(id, (float)v) : 0; }
    ParamValue PLUGIN_API getParamNormalized(ParamID id) override { return id == P_PRESET ? S.preset / (N_PRESETS - 1.) : id < P_COUNT ? toNorm(id, S.p[id]) : 0; }
    tresult PLUGIN_API setParamNormalized(ParamID id, ParamValue v) override { if (id >= P_COUNT) return kInvalidArgument; apply(id, v); return kResultOk; }
    tresult PLUGIN_API setComponentHandler(IComponentHandler* h) override { if (h == handler) return kResultOk; if (h) h->addRef(); if (handler) handler->release(); handler = h; return kResultOk; }
    IPlugView* PLUGIN_API createView(FIDString name) override;
};

#if SMTG_OS_WINDOWS
static const FIDString PLATFORM = kPlatformTypeHWND;
#elif SMTG_OS_MACOS
static const FIDString PLATFORM = kPlatformTypeNSView;
#else
static const FIDString PLATFORM = kPlatformTypeX11EmbedWindowID;
#endif

struct View : public IPlugView, public Front {
    Synth& P; IPlugFrame* frame = nullptr; Window* wnd = nullptr; int w = 960, h = 540; std::atomic<int> refs{1};
    View(Synth& p) : Front(p), P(p) { P.addRef(); scr.ownName = P.ownName; P.ownNew = false; }
    virtual ~View() { removed(); P.release(); }
    tresult PLUGIN_API queryInterface(const TUID id, void** o) override { if (FUnknownPrivate::iidEqual(id, IPlugView_iid) || FUnknownPrivate::iidEqual(id, FUnknown_iid)) { refs++; *o = static_cast<IPlugView*>(this); return kResultOk; } *o = nullptr; return kNoInterface; }
    uint32 PLUGIN_API addRef() override { return ++refs; }
    uint32 PLUGIN_API release() override { int r = --refs; if (!r) delete this; return r; }

    // ---- what the screen asks for ----
    void beginEdit(int id) override { if (P.handler) P.handler->beginEdit(id); }
    void edit(int id) override { if (P.handler) P.handler->performEdit(id, P.getParamNormalized(id)); }
    void endEdit(int id) override { if (P.handler) P.handler->endEdit(id); }
    void loaded() override { P.ownName = scr.ownName; for (int i = 0; i < P_COUNT; i++) { beginEdit(i); edit(i); endEdit(i); } }
    void saveOwn(const std::vector<Sound>& l) override { P.ownName = scr.ownName; Front::saveOwn(l); }

    // ---- window ----
    const uint32_t* tick() override {
        if (P.ownNew.exchange(false)) scr.ownName = P.ownName;
        if (P.changed.exchange(false)) { P.ownName.clear(); scr.ownName.clear(); if (P.handler) P.handler->restartComponent(kParamValuesChanged); }
        return Front::tick();
    }
    tresult PLUGIN_API isPlatformTypeSupported(FIDString t) override { return t && !strcmp(t, PLATFORM) ? kResultTrue : kResultFalse; }
    tresult PLUGIN_API attached(void* parent, FIDString t) override { if (isPlatformTypeSupported(t) != kResultTrue || wnd) return kResultFalse; wnd = openWindow(parent, w, h, *this, frame); return wnd ? kResultOk : kResultFalse; }
    tresult PLUGIN_API removed() override { if (wnd) { scr.up(); scr.keysUp(); delete wnd; wnd = nullptr; } return kResultOk; }
    tresult PLUGIN_API onWheel(float) override { return kResultFalse; }
    tresult PLUGIN_API onKeyDown(char16 k, int16, int16 m) override {      // for hosts that keep the keyboard to themselves
        int c = k | 32; bool ours = (m & kCommandKey) && !(m & kAlternateKey) && (c == 'z' || c == 'y'); return ours && undo(c == 'y' || m & kShiftKey) ? kResultTrue : kResultFalse;
    }
    tresult PLUGIN_API onKeyUp(char16, int16, int16) override { return kResultFalse; }
    tresult PLUGIN_API getSize(ViewRect* r) override { if (!r) return kInvalidArgument; *r = ViewRect(0, 0, w, h); return kResultOk; }
    tresult PLUGIN_API onSize(ViewRect* r) override { if (!r) return kInvalidArgument; w = std::max(1, (int)r->getWidth()); h = std::max(1, (int)r->getHeight()); if (wnd) wnd->resize(w, h); return kResultOk; }
    tresult PLUGIN_API onFocus(TBool) override { return kResultOk; }
    tresult PLUGIN_API setFrame(IPlugFrame* f) override { frame = f; return kResultOk; }
    tresult PLUGIN_API canResize() override { return kResultTrue; }
    tresult PLUGIN_API checkSizeConstraint(ViewRect* r) override { if (!r) return kInvalidArgument; int k = std::max(1, std::min(6, (int)std::lround(r->getWidth() / (double)Screen::W))); r->right = r->left + k * Screen::W; r->bottom = r->top + k * Screen::H; return kResultTrue; }      // whole pixels only
};
IPlugView* PLUGIN_API Synth::createView(FIDString n) { return n && !strcmp(n, ViewType::kEditor) ? new View(*this) : nullptr; }

struct Factory : public IPluginFactory2 {
    tresult PLUGIN_API queryInterface(const TUID id, void** o) override { if (FUnknownPrivate::iidEqual(id, FUnknown_iid) || FUnknownPrivate::iidEqual(id, IPluginFactory_iid) || FUnknownPrivate::iidEqual(id, IPluginFactory2_iid)) { *o = this; return kResultOk; } *o = nullptr; return kNoInterface; }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
    tresult PLUGIN_API getFactoryInfo(PFactoryInfo* i) override { *i = PFactoryInfo("DD11", "", "", PFactoryInfo::kUnicode); return kResultOk; }
    int32 PLUGIN_API countClasses() override { return 1; }
    tresult PLUGIN_API getClassInfo(int32 i, PClassInfo* c) override { if (i) return kInvalidArgument; *c = PClassInfo(CLASS_ID, PClassInfo::kManyInstances, kVstAudioEffectClass, "DD11"); return kResultOk; }
    tresult PLUGIN_API getClassInfo2(int32 i, PClassInfo2* c) override { if (i) return kInvalidArgument; *c = PClassInfo2(CLASS_ID, PClassInfo::kManyInstances, kVstAudioEffectClass, "DD11", 0, PlugType::kInstrumentSynth, "DD11", "1.0.0", kVstVersionString); return kResultOk; }
    tresult PLUGIN_API createInstance(FIDString cid, FIDString iid, void** o) override { *o = nullptr; if (!FUnknownPrivate::iidEqual(cid, CLASS_ID)) return kNoInterface; auto* s = new Synth; tresult r = s->queryInterface(iid, o); s->release(); return r; }
};
extern "C" {
SMTG_EXPORT_SYMBOL IPluginFactory* PLUGIN_API GetPluginFactory() { static Factory f; return &f; }
#if SMTG_OS_WINDOWS
SMTG_EXPORT_SYMBOL bool PLUGIN_API InitDll() { return true; }
SMTG_EXPORT_SYMBOL bool PLUGIN_API ExitDll() { return true; }
#elif SMTG_OS_MACOS
SMTG_EXPORT_SYMBOL bool bundleEntry(void*) { return true; }
SMTG_EXPORT_SYMBOL bool bundleExit() { return true; }
#else
SMTG_EXPORT_SYMBOL bool ModuleEntry(void*) { return true; }
SMTG_EXPORT_SYMBOL bool ModuleExit() { return true; }
#endif
}
