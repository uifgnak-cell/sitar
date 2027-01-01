// VST3 プラグイン (Windows / Linux / macOS)
#if !defined(_WIN32) && !defined(__APPLE__)
#define ST_X11 1
#endif
#ifdef _WIN32
#include "../platform/view_win.h"
#elif defined(__APPLE__)
#define ST_VIEWCLASS SitarVST3View
#include "../platform/view_mac.h"
#include "../platform/files_apple.h"
#else
#include "../platform/view_x11.h"
#endif
#include "../platform/devscan.h"
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "public.sdk/source/vst/vstaudioprocessoralgo.h"
#include "public.sdk/source/common/pluginview.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "pluginterfaces/vst/ivstrepresentation.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ustring.h"
#ifdef __SSE__
#include <xmmintrin.h>
#endif
using namespace Steinberg; using namespace Steinberg::Vst;
void st::Files::cOpen(void* c) { ((st::Files*)c)->open(); }
void st::Files::cSave(void* c, const char* n, const char*, const unsigned char* d, int l) { ((st::Files*)c)->save(n, d, l); }
static const FUID kUID(0x6A1E5C30, 0x4F7B4D19, 0x9B0E53A7, 0xC4D21F88);
enum { kCtl = 2000, kCC = 3000, kCC16 = 3200 }; // kCtl: ベンド・CC1・CC64 (チャンネルごと)、kCC: その他の CC (チャンネル 1〜15)、kCC16: チャンネル 16 (Launch Control XL 3 など)
static bool ccPass(int c) { return c >= 0 && c < 120 && c != 1 && (st::Core::ccOk(c) || c == 6); }
class SitarPlugin;

class SitarView : public CPluginView, public IPlugViewContentScaleSupport
#if ST_X11
    , public Linux::ITimerHandler, public Linux::IEventHandler
#endif
{
public:
    SitarView(SitarPlugin* p); ~SitarView() override;
    tresult PLUGIN_API isPlatformTypeSupported(FIDString t) override {
#ifdef _WIN32
        return strcmp(t, kPlatformTypeHWND) == 0 ? kResultTrue : kResultFalse;
#elif defined(__APPLE__)
        return strcmp(t, kPlatformTypeNSView) == 0 ? kResultTrue : kResultFalse;
#else
        return strcmp(t, kPlatformTypeX11EmbedWindowID) == 0 ? kResultTrue : kResultFalse;
#endif
    }
    tresult PLUGIN_API attached(void* parent, FIDString t) override; tresult PLUGIN_API removed() override; tresult PLUGIN_API onSize(ViewRect* r) override;
    tresult PLUGIN_API canResize() override { return kResultTrue; }
    tresult PLUGIN_API checkSizeConstraint(ViewRect* r) override { if (r->getWidth() < 780) r->right = r->left + 780; if (r->getHeight() < 410) r->bottom = r->top + 410; return kResultTrue; }
    tresult PLUGIN_API setContentScaleFactor(ScaleFactor f) override {
#ifdef __APPLE__
        return kResultFalse;   // macOS は座標がポイント単位なので拡大しない
#endif
        if (!isAttached() && f >= 1 && f <= 4) { rect = ViewRect(0, 0, (int32)(1100 * f), (int32)(580 * f)); } return kResultTrue; }
#if ST_X11
    void PLUGIN_API onTimer() override { view.frame(); }
    void PLUGIN_API onFDIsSet(Linux::FileDescriptor) override { view.events(); }
    IPtr<Linux::IRunLoop> loop;
#endif
    DELEGATE_REFCOUNT(CPluginView)
    tresult PLUGIN_API queryInterface(const TUID iid, void** obj) override {
        QUERY_INTERFACE(iid, obj, IPlugViewContentScaleSupport::iid, IPlugViewContentScaleSupport)
#if ST_X11
        QUERY_INTERFACE(iid, obj, Linux::ITimerHandler::iid, Linux::ITimerHandler)
        QUERY_INTERFACE(iid, obj, Linux::IEventHandler::iid, Linux::IEventHandler)
#endif
        return CPluginView::queryInterface(iid, obj); }
    SitarPlugin* plug; st::View view;
};

class SitarPlugin : public SingleComponentEffect, public IMidiMapping, public IXmlRepresentationController {
public:
    st::Core* core = new st::Core; st::App* app = nullptr; st::Files files;
    SitarPlugin() { st::Plat p; p.ctx = this; p.plugin = true; p.nowMs = st::nowMs; p.devScan = st::devScanOs;
#ifdef _WIN32
        p.dragFile = [](void* c, const char* n, const unsigned char* d, int l) { return st::dragOut(&((SitarPlugin*)c)->files, n, d, l); };
#endif
        p.openFile = [](void* c) { ((SitarPlugin*)c)->files.open(); }; p.saveFile = [](void* c, const char* n, const char*, const unsigned char* d, int l) { ((SitarPlugin*)c)->files.save(n, d, l); };
        p.paramEdit = [](void* c, int id, int ph, float v) { SitarPlugin* s = (SitarPlugin*)c; if (ph == 0) s->beginEdit((ParamID)id); else if (ph == 2) s->endEdit((ParamID)id); else { double n = st::paramNorm(id, v); s->SingleComponentEffect::setParamNormalized((ParamID)id, n); s->performEdit((ParamID)id, n); } };
        app = new st::App(core, p); files.app = app; core->ui.push(st::mk(st::C_PANIC)); }
    ~SitarPlugin() override { delete app; delete core->song; delete core; }
    static FUnknown* createInstance(void*) { return (IAudioProcessor*)new SitarPlugin; }
    tresult PLUGIN_API initialize(FUnknown* c) override {
        tresult r = SingleComponentEffect::initialize(c); if (r != kResultOk) return r; addAudioOutput(STR16("Stereo Out"), SpeakerArr::kStereo); addEventInput(STR16("MIDI In"), 16); addEventOutput(STR16("MIDI Out"), 16); core->sendOut = true;
        { FUnknownPtr<IHostApplication> ha(c); String128 w = {}; if (ha && ha->getName(w) == kResultOk) { char b[128]; int i = 0; for (; i < 127 && w[i]; i++) b[i] = w[i] < 128 ? (char)w[i] : '?'; b[i] = 0; core->flat = st::has(b, "ableton"); } }
        app->scanDev();
        for (int o = 0; o < st::P_COUNT; o++) { const int i = st::kShowOrder[o]; const st::ParamDef& d = st::kParams[i]; String128 t, u; UString(t, 128).fromAscii(""); str(t, d.name); str(u, d.unit);
            if (d.labels) { auto* p = new StringListParameter(t, (ParamID)i, nullptr, ParameterInfo::kCanAutomate | ParameterInfo::kIsList); for (int k = 0; k <= d.steps; k++) { String128 s; str(s, d.labels[k]); p->appendString(s); } p->getInfo().defaultNormalizedValue = st::paramNorm(i, d.def); p->setNormalized(st::paramNorm(i, d.def)); parameters.addParameter(p); }
            else { auto* p = new RangeParameter(t, (ParamID)i, u, d.lo, d.hi, d.def, d.steps, ParameterInfo::kCanAutomate); p->setPrecision(i == st::P_VOLUME || i == st::P_TUNE || i == st::P_VIBRATO ? 1 : 0); parameters.addParameter(p); } }
        for (int ch = 0; ch < 16; ch++) for (int k = 0; k < 3; k++) { char b[40]; snprintf(b, sizeof b, "MIDI %d %s", ch + 1, k == 0 ? "Pitch Bend" : k == 1 ? "Mod Wheel" : "Sustain"); String128 t; str(t, b); parameters.addParameter(t, nullptr, 0, k == 0 ? .5 : 0, ParameterInfo::kIsHidden, (ParamID)(kCtl + ch * 4 + k)); }
        for (int g = 0; g < 2; g++) for (int c = 0; c < 120; c++) if (ccPass(c)) { char b[32]; snprintf(b, sizeof b, g ? "MIDI 16 CC %d" : "MIDI CC %d", c); String128 t; str(t, b); parameters.addParameter(t, nullptr, 0, 0, ParameterInfo::kIsHidden, (ParamID)((g ? kCC16 : kCC) + c)); }
        return kResultOk; }
    static void str(String128 o, const char* s) { int n = 0, c; while (n < 127 && (c = st::Fonts::next(s))) o[n++] = (char16)c; o[n] = 0; }
    tresult PLUGIN_API setBusArrangements(SpeakerArrangement*, int32 ni, SpeakerArrangement* o, int32 no) override { return ni == 0 && no == 1 && o[0] == SpeakerArr::kStereo ? kResultTrue : kResultFalse; }
    tresult PLUGIN_API canProcessSampleSize(int32 s) override { return s == kSample32 ? kResultTrue : kResultFalse; }
    tresult PLUGIN_API setupProcessing(ProcessSetup& s) override { sr = (float)s.sampleRate; core->offline = s.processMode == kOffline; return SingleComponentEffect::setupProcessing(s); }
    tresult PLUGIN_API setActive(TBool on) override { if (on) { core->e.prepare(sr > 1000 ? sr : 48000); core->hostWas = false; } return SingleComponentEffect::setActive(on); }
    uint32 PLUGIN_API getTailSamples() override { return (uint32)(sr * 8); }
    float sr = 48000;
    void apply(ParamID id, double v) {
        if (id < st::P_COUNT) st::storef(core->e.p[id], st::paramFromNorm((int)id, (float)v));
        else if (id >= kCC16 && id < kCC16 + 128) core->midiMsg(0xBF, (int)(id - kCC16), (int)(v * 127 + .5), 16, false); else if (id >= kCC && id < kCC + 128) core->midiMsg(0xB0, (int)(id - kCC), (int)(v * 127 + .5), 16, false);
        else if (id >= kCtl && id < kCtl + 64) { int c = (int)(id - kCtl) / 4, k = (int)(id - kCtl) % 4; if (k == 0) { int b = (int)(v * 16383 + .5); core->midiMsg(0xE0 | c, b & 127, b >> 7, 16, false); } else core->midiMsg(0xB0 | c, k == 1 ? 1 : 64, (int)(v * 127 + .5), 16, false); } }
    // 鳴らした音を DAW へ。DAW 側で別トラックの MIDI 入力にこのプラグインを選ぶと録音できる
    void sendMidi(ProcessData& d, double n0) { st::OutMsg m; while (core->out.pop(m)) { if (!d.outputEvents) continue; int h = m.st & 0xF0, c = m.st & 15; if (h == 0x80 || (h == 0x90 && !m.d2)) { bool& o = sent[c][m.d1]; if (!o) continue; o = false; } else if (core->outMode == 0 || (core->outMode == 1 && m.src != 0)) continue;
        Event e; memset(&e, 0, sizeof e); e.sampleOffset = st::clampv((int32)(m.t - n0), (int32)0, d.numSamples - 1); e.flags = 0;
        if (h == 0x90 && m.d2) { sent[c][m.d1] = true; e.type = Event::kNoteOnEvent; e.noteOn.channel = (int16)c; e.noteOn.pitch = m.d1; e.noteOn.velocity = m.d2 / 127.f; e.noteOn.noteId = -1; }
        else if (h == 0x80 || h == 0x90) { e.type = Event::kNoteOffEvent; e.noteOff.channel = (int16)c; e.noteOff.pitch = m.d1; e.noteOff.noteId = -1; }
        else if (h == 0xE0 || h == 0xB0) { e.type = Event::kLegacyMIDICCOutEvent; e.midiCCOut.controlNumber = h == 0xE0 ? kPitchBend : m.d1; e.midiCCOut.channel = (int8)c; e.midiCCOut.value = (int8)(h == 0xE0 ? m.d1 : m.d2); e.midiCCOut.value2 = (int8)(h == 0xE0 ? m.d2 : 0); } else continue;
        d.outputEvents->addEvent(e); } }
    bool sent[16][128] = {};
    tresult PLUGIN_API process(ProcessData& d) override {
#ifdef __SSE__
        unsigned csr = _mm_getcsr(); _mm_setcsr(csr | 0x8040);
#endif
        if (d.inputParameterChanges) for (int32 i = 0; i < d.inputParameterChanges->getParameterCount(); i++) if (auto* q = d.inputParameterChanges->getParameterData(i)) { int32 o; ParamValue v; ParamID id = q->getParameterId(); if (id < st::P_COUNT && q->getPointCount() && q->getPoint(q->getPointCount() - 1, o, v) == kResultTrue) apply(id, v); }
        if (d.numSamples > 0 && d.numOutputs > 0 && d.outputs[0].numChannels >= 2 && d.symbolicSampleSize == kSample32) {
            float* L = d.outputs[0].channelBuffers32[0]; float* R = d.outputs[0].channelBuffers32[1]; ProcessContext* pc = d.processContext; st::HostTime ht; ht.valid = true;
            if (pc) { ht.playing = (pc->state & ProcessContext::kPlaying) != 0 && (pc->state & ProcessContext::kProjectTimeMusicValid) != 0; ht.ppq = pc->projectTimeMusic; if (pc->state & ProcessContext::kTempoValid) ht.bpm = (float)pc->tempo; else ht.valid = false; } else ht.valid = false;
            // 音符と CC を時刻順に並べ、その位置で区切って処理する
            struct It { int32 at; int kind; int a, b; float v; }; static thread_local It it[1024]; int n = 0;
            if (d.inputParameterChanges) for (int32 i = 0; i < d.inputParameterChanges->getParameterCount(); i++) if (auto* q = d.inputParameterChanges->getParameterData(i)) { ParamID id = q->getParameterId(); if (id < kCtl) continue; for (int32 k = 0; k < q->getPointCount() && n < 1024; k++) { int32 o; ParamValue v; if (q->getPoint(k, o, v) == kResultTrue) it[n++] = It{o, 0, (int)id, 0, (float)v}; } }
            if (d.inputEvents) for (int32 i = 0; i < d.inputEvents->getEventCount() && n < 1024; i++) { Event e; if (d.inputEvents->getEvent(i, e) != kResultOk) continue; if (e.type == Event::kNoteOnEvent) it[n++] = It{e.sampleOffset, e.noteOn.velocity > 0 ? 2 : 1, e.noteOn.pitch, e.noteOn.channel & 15, e.noteOn.velocity}; else if (e.type == Event::kNoteOffEvent) it[n++] = It{e.sampleOffset, 1, e.noteOff.pitch, e.noteOff.channel & 15, 0}; }
            for (int i = 1; i < n; i++) { It x = it[i]; int j = i; while (j > 0 && (it[j - 1].at > x.at)) { it[j] = it[j - 1]; j--; } it[j] = x; }
            int32 at = 0; int k = 0; double n0 = core->now; core->drain(); while (at < d.numSamples) { while (k < n && it[k].at <= at) { const It& x = it[k++]; int p = st::clampv(x.a, 0, 127); if (x.kind == 0) apply((ParamID)x.a, x.v); else if (core->novation(x.kind == 2 ? 0x90 : 0x80, x.b, p, x.kind == 2 ? st::tmax(1, (int)(x.v * 127 + .5f)) : 0, -1)) {} else if (x.kind == 2) core->liveNote(p, x.v, 16 + x.b); else core->liveOff(p, 16 + x.b); }
                int32 nx = k < n ? st::tmin(it[k].at, d.numSamples) : d.numSamples; if (nx <= at) nx = at + 1; st::HostTime h2 = ht; h2.ppq += at / (double)sr * ht.bpm / 60.0; core->process(L + at, R + at, nx - at, &h2); at = nx; }
            d.outputs[0].silenceFlags = 0; sendMidi(d, n0); }
#ifdef __SSE__
        _mm_setcsr(csr);
#endif
        return kResultOk; }
    tresult PLUGIN_API setParamNormalized(ParamID id, ParamValue v) override { tresult r = SingleComponentEffect::setParamNormalized(id, v); if (r == kResultOk && id < st::P_COUNT) st::storef(core->e.p[id], st::paramFromNorm((int)id, (float)v)); return r; }
    tresult PLUGIN_API getState(IBStream* s) override { st::Vec<unsigned char> o; app->saveState(o); int32 n = 0; return s->write(o.d, o.n, &n) == kResultOk && n == o.n ? kResultOk : kResultFalse; }
    tresult PLUGIN_API setState(IBStream* s) override { std::vector<unsigned char> v; char b[16384]; int32 n = 0; while (s->read(b, sizeof b, &n) == kResultOk && n > 0) { v.insert(v.end(), b, b + n); if (v.size() > (64u << 20)) return kResultFalse; n = 0; } if (!app->loadState(v.data(), (int)v.size())) return kResultFalse; for (int i = 0; i < st::P_COUNT; i++) SingleComponentEffect::setParamNormalized((ParamID)i, st::paramNorm(i, app->P(i))); if (componentHandler) componentHandler->restartComponent(kParamValuesChanged); return kResultOk; }
    IPlugView* PLUGIN_API createView(const char* n) override { return n && !strcmp(n, ViewType::kEditor) ? new SitarView(this) : nullptr; }
    tresult PLUGIN_API getMidiControllerAssignment(int32 bus, int16 ch, CtrlNumber c, ParamID& id) override { if (bus != 0 || ch < 0 || ch > 15) return kResultFalse; int k = c == kPitchBend ? 0 : c == kCtrlModWheel ? 1 : c == kCtrlSustainOnOff ? 2 : -1; if (k < 0) { if (!ccPass(c)) return kResultFalse; id = (ParamID)((ch == 15 ? kCC16 : kCC) + c); return kResultTrue; } id = (ParamID)(kCtl + ch * 4 + k); return kResultTrue; }
    // Cubase などのクイックコントロール向け。よく使う順に 8 つずつ並べる
    tresult PLUGIN_API getXmlRepresentationStream(RepresentationInfo& info, IBStream* s) override {
        if (!s || strcmp(info.name, GENERIC_8_CELLS)) return kResultFalse; std::string x = "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<!DOCTYPE vstXML PUBLIC \"-//Steinberg//DTD VST Remote 1.1//EN\" \"http://dtd.steinberg.net/VST-Remote-1.1.dtd\">\n<vstXML version=\"1.0\">\n"; char b[256], id[33]; kUID.toString(id);
        snprintf(b, sizeof b, "<plugin classID=\"%s\" name=\"Sitar\" vendor=\"Sitar\"/>\n<originator>Sitar</originator>\n", id); x += b; snprintf(b, sizeof b, "<representation vendor=\"%.63s\" name=\"%.63s\" version=\"%.63s\">\n", info.vendor, info.name, info.version); x += b;
        static const char* const pg[4] = {"音色", "音色と演奏", "調弦とコード", "そのほか"};
        for (int p = 0; p < 4; p++) { snprintf(b, sizeof b, "<page name=\"%s\">\n", pg[p]); x += b; for (int k = 0; k < 8; k++) { int o = p * 8 + k; if (o >= st::P_COUNT) { x += "<cell/>\n"; continue; } int i = st::kShowOrder[o]; snprintf(b, sizeof b, "<cell><layer type=\"%s\" parameterID=\"%d\"><titleDisplay><name>%s</name></titleDisplay></layer></cell>\n", st::kParams[i].steps == 1 ? "switch" : "knob", i, st::kParams[i].name); x += b; } x += "</page>\n"; }
        x += "</representation>\n</vstXML>\n"; int32 n = 0; return s->write((void*)x.data(), (int32)x.size(), &n) == kResultOk && n == (int32)x.size() ? kResultTrue : kResultFalse; }
    OBJ_METHODS(SitarPlugin, SingleComponentEffect) DEFINE_INTERFACES DEF_INTERFACE(IMidiMapping) DEF_INTERFACE(IXmlRepresentationController) END_DEFINE_INTERFACES(SingleComponentEffect) REFCOUNT_METHODS(SingleComponentEffect)
};
SitarView::SitarView(SitarPlugin* p) : plug(p) { rect = ViewRect(0, 0, 1100, 580); plug->addRef(); view.app = p->app; view.files = &p->files; }
SitarView::~SitarView() { view.destroy(); plug->release(); }
tresult PLUGIN_API SitarView::attached(void* parent, FIDString t) {
    if (isPlatformTypeSupported(t) != kResultTrue) return kResultFalse;
#ifdef _WIN32
    if (!view.create(parent, rect.getWidth(), rect.getHeight(), L"")) return kResultFalse;
#elif defined(__APPLE__)
    if (!view.create(parent, rect.getWidth(), rect.getHeight())) return kResultFalse;
#else
    if (!view.create((unsigned long)parent, rect.getWidth(), rect.getHeight(), "")) return kResultFalse;
    FUnknownPtr<Linux::IRunLoop> l(plugFrame); if (l) { loop = l.getInterface(); loop->registerTimer(this, 16); loop->registerEventHandler(this, view.fd()); } view.frame();
#endif
    return CPluginView::attached(parent, t); }
tresult PLUGIN_API SitarView::removed() {
#if ST_X11
    if (loop) { loop->unregisterEventHandler(this); loop->unregisterTimer(this); loop = nullptr; }
#endif
    view.destroy(); return CPluginView::removed(); }
tresult PLUGIN_API SitarView::onSize(ViewRect* r) { if (!r) return kInvalidArgument; view.resize(r->getWidth(), r->getHeight()); return CPluginView::onSize(r); }

BEGIN_FACTORY_DEF("Sitar", "", "")
DEF_CLASS2(INLINE_UID_FROM_FUID(kUID), PClassInfo::kManyInstances, kVstAudioEffectClass, "Sitar", 0, PlugType::kInstrumentSynth, "1.2.1", kVstVersionString, SitarPlugin::createInstance)
END_FACTORY
