#import "Synth.h"
#import <AVFoundation/AVFoundation.h>
#include "instrument.h"

static constexpr double RATE = 48000;      // always: the system converts when headphones want something else

/// Sound out. Starts again by itself after a call, an alarm, or other headphones.
@interface Audio : NSObject
- (instancetype)initWithRig:(Rig *)rig;
- (void)start;
- (void)stop;
@property (readonly) BOOL running;
@property (readonly) NSString *describe;
@end

@implementation Audio {
    Rig *_rig;
    AVAudioEngine *_engine;
    BOOL _wanted;
    std::atomic<float> _load;
}

- (instancetype)initWithRig:(Rig *)rig {
    self = [super init];
    _rig = rig;
    _rig->prepare(RATE);
    NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
    [center addObserver:self selector:@selector(interrupted:) name:AVAudioSessionInterruptionNotification object:nil];
    [center addObserver:self selector:@selector(changed:) name:AVAudioEngineConfigurationChangeNotification object:nil];
    [center addObserver:self selector:@selector(reset:) name:AVAudioSessionMediaServicesWereResetNotification object:nil];
    return self;
}

- (void)start {
    _wanted = YES;
    [self open];
}

- (void)stop {
    _wanted = NO;
    [_engine stop];
    _rig->silence();
    [AVAudioSession.sharedInstance setActive:NO withOptions:AVAudioSessionSetActiveOptionNotifyOthersOnDeactivation error:nil];
}

- (BOOL)running { return _engine.running; }

- (void)open {
    if (!_wanted || _engine.running) return;
    AVAudioSession *session = AVAudioSession.sharedInstance;
    NSError *error = nil;
    [session setCategory:AVAudioSessionCategoryPlayback mode:AVAudioSessionModeDefault options:AVAudioSessionCategoryOptionMixWithOthers error:&error];      // also with the silent switch on, and along with other music
    [session setPreferredSampleRate:RATE error:nil];
    [session setPreferredIOBufferDuration:128 / RATE error:nil];
    if (![session setActive:YES error:&error]) return NSLog(@"d11: no audio session: %@", error);
    if (!_engine) [self build];
    if (![_engine startAndReturnError:&error]) NSLog(@"d11: no sound: %@", error);
}

- (void)build {
    Rig *rig = _rig;
    std::atomic<float> *load = &_load;
    AVAudioFormat *format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:RATE channels:2];
    AVAudioSourceNode *source = [[AVAudioSourceNode alloc] initWithFormat:format renderBlock:^OSStatus(BOOL *, const AudioTimeStamp *, AVAudioFrameCount frames, AudioBufferList *out) {
        auto t = std::chrono::steady_clock::now();
        float both[2 * 256];
        for (unsigned at = 0; at < frames;) {
            int n = std::min(frames - at, 256u);
            rig->render(both, n);
            for (unsigned b = 0; b < out->mNumberBuffers; b++) { float *to = (float *)out->mBuffers[b].mData + at; for (int i = 0; i < n; i++) to[i] = both[2 * i]; }
            at += n;
        }
        std::chrono::duration<float> took = std::chrono::steady_clock::now() - t;
        load->store(std::max(load->load(), took.count() * (float)RATE / frames));
        return noErr;
    }];
    _engine = [AVAudioEngine new];
    [_engine attachNode:source];
    [_engine connect:source to:_engine.mainMixerNode format:format];
    [_engine prepare];
}

- (void)interrupted:(NSNotification *)note {
    if ([note.userInfo[AVAudioSessionInterruptionTypeKey] unsignedIntegerValue] == AVAudioSessionInterruptionTypeEnded) dispatch_async(dispatch_get_main_queue(), ^{ [self open]; });
}

- (void)changed:(NSNotification *)note { dispatch_async(dispatch_get_main_queue(), ^{ [self open]; }); }

- (void)reset:(NSNotification *)note {
    dispatch_async(dispatch_get_main_queue(), ^{ self->_engine = nil; [self open]; });
}

- (NSString *)describe {
    AVAudioSession *s = AVAudioSession.sharedInstance;
    return [NSString stringWithFormat:@"running=%d peak=%.3f load=%.2f rate=%.0f buffer=%.0f latency=%.1fms", _engine.running, _rig->peak.exchange(0), _load.exchange(0), s.sampleRate, s.IOBufferDuration * s.sampleRate, (s.outputLatency + s.IOBufferDuration) * 1000];
}
@end

static Instrument *app;
static Audio *audio;

@implementation Synth
+ (void)startIn:(NSString *)files state:(NSString *)state {
    if (app) return;
    folder = files.fileSystemRepresentation;
    app = new Instrument;
    app->withSettings();
    app->restore(state.UTF8String);
    audio = [[Audio alloc] initWithRig:&app->sound];
}
+ (NSString *)state { return @(app->save().c_str()); }

+ (void)play { [audio start]; }
+ (void)stop { [audio stop]; }
+ (BOOL)playing { return audio.running; }
+ (double)rate { return RATE; }
+ (NSString *)describe { return audio.describe; }

+ (void)note:(int)n velocity:(float)v on:(BOOL)on { app->sound.play(n, v, on); }
+ (void)midi:(const uint8_t *)bytes count:(int)count { app->sound.midi(bytes, count); }
+ (void)midiOff { app->sound.midiOff(); }
+ (BOOL)piano { return app->sound.piano; }
+ (void)setPiano:(BOOL)on { app->sound.piano = on; }
+ (BOOL)metronome { return app->sound.metronome.on; }
+ (void)setMetronome:(BOOL)on { app->sound.metronome.on = on; }
+ (BOOL)countIn { return app->sound.metronome.countIn; }
+ (void)setCountIn:(BOOL)on { app->sound.metronome.countIn = on; }
+ (BOOL)busy { return app->sound.looper.state != Looper::EMPTY || app->sound.metronome.on || app->sound.recorder.on; }
+ (BOOL)lit:(int)n { return app->sound.lit(n); }
+ (unsigned)played { return app->sound.played; }
+ (BOOL)drums { return app->sound.drums(); }
+ (int)octave { return app->sound.core.S.octave; }
+ (void)setOctave:(int)o { app->face.scr.setOctave(o); }

+ (void)say:(NSString *)text { app->news = text.UTF8String; }
+ (void)roomy:(BOOL)on { app->panel.roomy = on; }
+ (int)drawPanel:(uint32_t *)out { return app->drawPanel(out); }
+ (int)drawBar:(uint32_t *)out width:(int)w { return app->bar.draw(out, w); }
+ (int)downX:(int)x y:(int)y { return app->panel.down(x, y); }
+ (void)moveX:(int)x y:(int)y { app->panel.move(x, y); }
+ (void)up { app->panel.up(); }
+ (void)scroll:(int)rows { app->face.wheel(110, 60, -rows); }
+ (int)barDownX:(int)x y:(int)y { return app->bar.down(x, y); }
+ (void)barMove:(int)x { app->bar.move(x); }
+ (void)barUp { app->bar.up(); }

+ (BOOL)record:(NSString *)path { return audio.running && app->sound.recorder.start(path.fileSystemRepresentation); }
+ (void)recordStop { app->sound.recorder.stop(); }
+ (BOOL)recording { return app->sound.recorder.on; }
@end
