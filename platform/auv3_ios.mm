// AUv3 (iPhone / iPad の GarageBand、Logic Pro for iPad、Cubasis などから使う)
#include "canvas_ios.h"
#import <AudioToolbox/AudioToolbox.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreAudioKit/CoreAudioKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
using namespace st;
// 音声スレッドから触るものだけをまとめる (Objective-C の self は使わない)
struct Rend { Core* core; float sr = 44100; std::vector<float> L, R; AUHostMusicalContextBlock music; AUHostTransportStateBlock transport; AUMIDIOutputEventBlock midiOut; bool sent[16][128] = {}; };
@class SitarAUController;
@interface SitarAU : AUAudioUnit { @public Rend r; App* app; __weak SitarAUController* ctl; AUAudioUnitBus* bus; AUAudioUnitBusArray* arr; AUParameterObserverToken tok; } @end
@interface SitarAUController : AUViewController <AUAudioUnitFactory, UIDocumentPickerDelegate> { @public SitarAU* au; SitarCanvas* cv; CADisplayLink* link; BOOL saving; }
- (void)pickOpen;
- (void)pickSave:(NSData*)d name:(NSString*)n;
@end
static void sendMidi(Rend* r, double n0, AUEventSampleTime t0, int frames) {
    OutMsg m; while (r->core->out.pop(m)) { if (!r->midiOut) continue; int h = m.st & 0xF0, c = m.st & 15; if (h == 0x80 || (h == 0x90 && !m.d2)) { bool& o = r->sent[c][m.d1]; if (!o) continue; o = false; } else { if (r->core->outMode == 0 || (r->core->outMode == 1 && m.src != 0)) continue; if (h == 0x90) r->sent[c][m.d1] = true; }
        uint8_t b[3] = {m.st, m.d1, m.d2}; r->midiOut(t0 + clampv((int)(m.t - n0), 0, frames - 1), 0, h == 0xC0 || h == 0xD0 ? 2 : 3, b); } }
@implementation SitarAU
- (instancetype)initWithComponentDescription:(AudioComponentDescription)d options:(AudioComponentInstantiationOptions)o error:(NSError**)e {
    if (!(self = [super initWithComponentDescription:d options:o error:e])) return nil;
    r.core = new Core; r.core->sendOut = true; r.L.resize(8192); r.R.resize(8192);
    Plat p; p.ctx = (__bridge void*)self; p.plugin = true; p.android = true; p.nowMs = nowMs;
    p.openFile = [](void* c) { [((__bridge SitarAU*)c)->ctl pickOpen]; };
    p.saveFile = [](void* c, const char* n, const char*, const unsigned char* q, int l) { [((__bridge SitarAU*)c)->ctl pickSave:[NSData dataWithBytes:q length:(NSUInteger)l] name:[NSString stringWithUTF8String:safeName(n).c_str()]]; };
    p.paramEdit = [](void* c, int id_, int ph, float v) { SitarAU* s = (__bridge SitarAU*)c; AUParameter* q = [s.parameterTree parameterWithAddress:(AUParameterAddress)id_]; [q setValue:v originator:s->tok atHostTime:0 eventType:ph == 0 ? AUParameterAutomationEventTypeTouch : ph == 2 ? AUParameterAutomationEventTypeRelease : AUParameterAutomationEventTypeValue]; };
    app = new App(r.core, p);
    AVAudioFormat* f = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:44100 channels:2]; bus = [[AUAudioUnitBus alloc] initWithFormat:f error:e]; if (!bus) return nil; bus.maximumChannelCount = 2; arr = [[AUAudioUnitBusArray alloc] initWithAudioUnit:self busType:AUAudioUnitBusTypeOutput busses:@[ bus ]];
    NSMutableArray* ps = [NSMutableArray array];
    for (int i = 0; i < P_COUNT; i++) { const ParamDef& q = kParams[i]; NSMutableArray* names = nil; if (q.labels) { names = [NSMutableArray array]; for (int k = 0; k <= q.steps; k++) [names addObject:[NSString stringWithUTF8String:q.labels[k]]]; }
        AudioUnitParameterUnit un = q.labels ? kAudioUnitParameterUnit_Indexed : i == P_VOLUME ? kAudioUnitParameterUnit_Decibels : !strcmp(q.unit, "Hz") ? kAudioUnitParameterUnit_Hertz : !strcmp(q.unit, "ms") ? kAudioUnitParameterUnit_Milliseconds : !strcmp(q.unit, "%") ? kAudioUnitParameterUnit_Percent : kAudioUnitParameterUnit_Generic;
        AUParameter* a = [AUParameterTree createParameterWithIdentifier:[NSString stringWithUTF8String:q.key] name:[NSString stringWithUTF8String:q.name] address:(AUParameterAddress)i min:q.lo max:q.hi unit:un unitName:nil flags:kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable valueStrings:names dependentParameters:nil]; a.value = q.def; [ps addObject:a]; }
    AUParameterTree* t = [AUParameterTree createTreeWithChildren:ps]; Core* co = r.core;
    t.implementorValueObserver = ^(AUParameter* q, AUValue v) { if (q.address < P_COUNT) storef(co->e.p[q.address], clampv(v, kParams[q.address].lo, kParams[q.address].hi)); };
    t.implementorValueProvider = ^AUValue(AUParameter* q) { return q.address < P_COUNT ? loadf(co->e.p[q.address]) : 0; };
    t.implementorStringFromValueCallback = ^NSString*(AUParameter* q, const AUValue* v) { char b[64] = ""; if (q.address < P_COUNT) paramText((int)q.address, v ? *v : q.value, b, sizeof b); return [NSString stringWithUTF8String:b]; };
    self.parameterTree = t; tok = [t tokenByAddingParameterObserver:^(AUParameterAddress a, AUValue v) { (void)a; (void)v; }]; self.maximumFramesToRender = 4096; return self; }
- (void)dealloc { delete app; delete r.core->song; delete r.core; }
- (AUAudioUnitBusArray*)outputBusses { return arr; }
- (NSArray<NSString*>*)MIDIOutputNames { return @[ @"Sitar" ]; }
- (NSTimeInterval)tailTime { return 8; }
- (BOOL)allocateRenderResourcesAndReturnError:(NSError**)e { if (![super allocateRenderResourcesAndReturnError:e]) return NO; r.sr = (float)bus.format.sampleRate; size_t n = (size_t)self.maximumFramesToRender + 16; r.L.resize(n); r.R.resize(n); r.core->e.prepare(r.sr); r.core->hostWas = false; r.music = self.musicalContextBlock; r.transport = self.transportStateBlock; r.midiOut = self.MIDIOutputEventBlock; return YES; }
- (void)deallocateRenderResources { [super deallocateRenderResources]; r.music = nil; r.transport = nil; r.midiOut = nil; }
- (AUInternalRenderBlock)internalRenderBlock {
    Rend* q = &r;
    return ^AUAudioUnitStatus(AudioUnitRenderActionFlags* fl, const AudioTimeStamp* ts, AVAudioFrameCount n, NSInteger b, AudioBufferList* out, const AURenderEvent* ev, AURenderPullInputBlock pull) {
        if (n + 1 > q->L.size() || out->mNumberBuffers < 1) return kAudioUnitErr_TooManyFramesToProcess; Core* c = q->core;
        float* L = q->L.data(); float* R = q->R.data(); HostTime ht; double bpm = 0, beat = 0; AUHostTransportStateFlags tf = 0;
        if (q->music && q->music(&bpm, nullptr, nullptr, &beat, nullptr, nullptr) && bpm > 0) { ht.valid = true; ht.bpm = (float)bpm; ht.ppq = beat; } if (ht.valid && q->transport && q->transport(&tf, nullptr, nullptr, nullptr)) ht.playing = (tf & AUHostTransportStateMoving) != 0;
        AUEventSampleTime t0 = (AUEventSampleTime)ts->mSampleTime; double n0 = c->now; int at = 0, N = (int)n; c->drain();
        while (at < N) {
            while (ev) { long long o = ev->head.eventSampleTime < 0 ? 0 : ev->head.eventSampleTime - t0; if (o > at) break;
                if (ev->head.eventType == AURenderEventMIDI) { const AUMIDIEvent& m = ev->MIDI; if (m.length >= 1 && m.data[0] >= 0x80 && m.data[0] < 0xF0) c->midiMsg(m.data[0], m.length > 1 ? m.data[1] & 127 : 0, m.length > 2 ? m.data[2] & 127 : 0, 16, false); }
                else if ((ev->head.eventType == AURenderEventParameter || ev->head.eventType == AURenderEventParameterRamp) && ev->parameter.parameterAddress < P_COUNT) storef(c->e.p[ev->parameter.parameterAddress], ev->parameter.value);
                ev = ev->head.next; }
            int nx = N; if (ev && ev->head.eventSampleTime >= 0) { long long o = ev->head.eventSampleTime - t0; if (o > at && o < N) nx = (int)o; }
            HostTime h2 = ht; h2.ppq += at / (double)q->sr * ht.bpm / 60.0; c->process(L + at, R + at, nx - at, &h2); at = nx; }
        for (UInt32 i = 0; i < out->mNumberBuffers; i++) { float* s = i ? R : L; AudioBuffer& o = out->mBuffers[i]; o.mDataByteSize = n * 4; if (!o.mData) o.mData = s; else memcpy(o.mData, s, n * 4); }
        sendMidi(q, n0, t0, N); return noErr; }; }
- (NSDictionary<NSString*, id>*)fullState { NSMutableDictionary* d = [NSMutableDictionary dictionaryWithDictionary:[super fullState] ?: @{}]; Vec<unsigned char> o; app->saveState(o); d[@"sitar"] = [NSData dataWithBytes:o.d length:(NSUInteger)o.n]; return d; }
- (void)setFullState:(NSDictionary<NSString*, id>*)s { [super setFullState:s]; NSData* d = s[@"sitar"]; if (![d isKindOfClass:[NSData class]]) return; void (^go)(void) = ^{ self->app->loadState((const unsigned char*)d.bytes, (int)d.length); }; if ([NSThread isMainThread]) go(); else dispatch_async(dispatch_get_main_queue(), go); }
@end
@implementation SitarAUController
- (AUAudioUnit*)createAudioUnitWithComponentDescription:(AudioComponentDescription)d error:(NSError**)e { SitarAU* a = [[SitarAU alloc] initWithComponentDescription:d options:0 error:e]; if (!a) return nil; a->ctl = self; au = a; dispatch_async(dispatch_get_main_queue(), ^{ [self connect]; }); return a; }
- (void)connect { if (au && cv) cv->ap = au->app; }
- (void)viewDidLoad { [super viewDidLoad]; self.preferredContentSize = CGSizeMake(1100, 500); self.view.backgroundColor = [UIColor colorWithRed:11 / 255.0 green:29 / 255.0 blue:31 / 255.0 alpha:1]; cv = [[SitarCanvas alloc] initWithFrame:self.view.bounds]; cv.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight; [self.view addSubview:cv]; [self connect]; }
- (void)viewWillAppear:(BOOL)a { [super viewWillAppear:a]; [self connect]; if (!link) { link = [CADisplayLink displayLinkWithTarget:self selector:@selector(tick)]; [link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes]; } }
- (void)viewDidDisappear:(BOOL)a { [super viewDidDisappear:a]; [link invalidate]; link = nil; [cv releaseAll]; }
- (void)tick { [cv frameTick]; }
- (void)pickOpen { saving = NO; UTType* m = [UTType typeWithIdentifier:@"public.midi-audio"]; UIDocumentPickerViewController* p = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:m ? @[ m, UTTypeData ] : @[ UTTypeData ] asCopy:YES]; p.delegate = self; [cv releaseAll]; [self presentViewController:p animated:YES completion:nil]; }
- (void)pickSave:(NSData*)d name:(NSString*)n { NSString* f = [NSTemporaryDirectory() stringByAppendingPathComponent:n ?: @"sitar"]; if (![d writeToFile:f atomically:YES]) { au->app->toast("保存用のファイルを作れませんでした"); return; } saving = YES; UIDocumentPickerViewController* p = [[UIDocumentPickerViewController alloc] initForExportingURLs:@[ [NSURL fileURLWithPath:f] ] asCopy:YES]; p.delegate = self; [cv releaseAll]; [self presentViewController:p animated:YES completion:nil]; }
- (void)documentPicker:(UIDocumentPickerViewController*)c didPickDocumentsAtURLs:(NSArray<NSURL*>*)u { if (!u.count || !au) return; if (saving) { std::string s = std::string("「") + u[0].lastPathComponent.UTF8String + "」に保存しました"; au->app->toast(s.c_str()); return; } NSData* d = [NSData dataWithContentsOfURL:u[0]]; if (d) au->app->fileOpened((const unsigned char*)d.bytes, (int)d.length, u[0].lastPathComponent.UTF8String); else au->app->toast("ファイルを読めませんでした"); }
@end
