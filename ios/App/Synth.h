#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// The C++ side, for Swift. Everything but midi: on the main thread.
@interface Synth : NSObject
+ (void)startIn:(NSString *)files state:(NSString *)state;
@property (class, readonly) NSString *state;

+ (void)play;
+ (void)stop;
@property (class, readonly) BOOL playing;
@property (class, readonly) double rate;
@property (class, readonly) NSString *describe;

+ (void)note:(int)n velocity:(float)v on:(BOOL)on;
+ (void)midi:(const uint8_t *)bytes count:(int)count;
+ (void)midiOff;
/// Real keys are connected: they get a wider range of touch.
@property (class) BOOL piano;
@property (class) BOOL metronome;
@property (class) BOOL countIn;
/// A loop, the metronome or a recording is going on, without anybody playing.
@property (class, readonly) BOOL busy;
+ (BOOL)lit:(int)n;
@property (class, readonly) unsigned played;
@property (class, readonly) BOOL drums;
@property (class) int octave;

/// Shown in place of the sound's name; "" takes it away.
+ (void)say:(NSString *)text;
+ (void)roomy:(BOOL)on;
+ (int)drawPanel:(uint32_t *)out;
+ (int)drawBar:(uint32_t *)out width:(int)w;
/// 1: the settings button, 2: what say shows.
+ (int)downX:(int)x y:(int)y;
+ (void)moveX:(int)x y:(int)y;
+ (void)up;
+ (void)scroll:(int)rows;
/// 1: the record button, 4: the settings button.
+ (int)barDownX:(int)x y:(int)y;
+ (void)barMove:(int)x;
+ (void)barUp;

+ (BOOL)record:(NSString *)path;
+ (void)recordStop;
@property (class, readonly) BOOL recording;
@end

NS_ASSUME_NONNULL_END
