#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/common/memorystream.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/gui/iplugview.h"
#include <X11/Xlib.h>
#include <unistd.h>
#include <vector>
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
using namespace Steinberg; using namespace Steinberg::Vst;
struct Fr : IPlugFrame, Linux::IRunLoop { std::vector<Linux::ITimerHandler*> t; std::vector<Linux::IEventHandler*> e;
 tresult PLUGIN_API resizeView(IPlugView*v,ViewRect*r)override{return v->onSize(r);} tresult PLUGIN_API registerEventHandler(Linux::IEventHandler*h,int)override{e.push_back(h);return 0;} tresult PLUGIN_API unregisterEventHandler(Linux::IEventHandler*)override{e.clear();return 0;} tresult PLUGIN_API registerTimer(Linux::ITimerHandler*h,uint64)override{t.push_back(h);return 0;} tresult PLUGIN_API unregisterTimer(Linux::ITimerHandler*)override{t.clear();return 0;}
 tresult PLUGIN_API queryInterface(const TUID i,void**o)override{ if(FUnknownPrivate::iidEqual(i,Linux::IRunLoop::iid)){*o=(Linux::IRunLoop*)this;return 0;} *o=nullptr;return kNoInterface;} uint32 PLUGIN_API addRef()override{return 1;} uint32 PLUGIN_API release()override{return 1;} };
int main(int,char**a){ std::string er; auto m=VST3::Hosting::Module::create(a[1],er); if(!m){puts(er.c_str());return 1;} auto f=m->getFactory(); HostApplication app; 
 auto mk=[&]{ auto c=f.createInstance<IComponent>(f.classInfos()[0].ID()); c->initialize(&app); return c; }; auto c=mk(); FUnknownPtr<IEditController> ec(c); 
 Display*d=XOpenDisplay(0); Window w=XCreateSimpleWindow(d,DefaultRootWindow(d),0,0,1300,800,0,0,0x333333); XMapWindow(d,w); XSync(d,0); Fr fr;
 for(int k=0;k<3;k++){ IPlugView*v=ec->createView("editor"); v->setFrame(&fr); printf("attach %d\n",v->attached((void*)w,"X11EmbedWindowID")); for(int i=0;i<40;i++){for(auto*t:fr.t)t->onTimer();usleep(16000);} 
  if(k==2){ system("xdotool mousemove 240 25 click 1"); for(int i=0;i<20;i++){for(auto*t:fr.t)t->onTimer();usleep(16000);} ViewRect r(0,0,1300,800);v->onSize(&r); for(int i=0;i<20;i++){for(auto*t:fr.t)t->onTimer();usleep(16000);} system("ffmpeg -v error -y -f x11grab -video_size 1400x900 -i :7 -frames:v 1 /tmp/ed.png"); }
  v->removed(); v->release(); }
 ec->setParamNormalized(1,.9); MemoryStream s; c->getState(&s); s.seek(0,IBStream::kIBSeekSet,0); auto c2=mk(); FUnknownPtr<IEditController> e2(c2); int ok=c2->setState(&s); printf("state %d jawari %.2f (0.90)\n",ok,e2->getParamNormalized(1));
 { // コードの MIDI 出力と CC の割り当て
  FUnknownPtr<IAudioProcessor> ap(c2); ProcessSetup ps{kRealtime,kSample32,512,48000}; ap->setupProcessing(ps); c2->activateBus(kAudio,kOutput,0,true); c2->activateBus(kEvent,kInput,0,true); c2->activateBus(kEvent,kOutput,0,true); c2->setActive(true); ap->setProcessing(true);
  printf("event out buses %d\n",c2->getBusCount(kEvent,kOutput)); static float L[512],R[512]; float*ch[2]={L,R}; int on=0,off=0; std::vector<int> pos;
  for(int b=0;b<40;b++){ ParameterChanges pc; EventList in,out; AudioBusBuffers ab; ab.numChannels=2; ab.channelBuffers32=ch; ProcessData d; d.numSamples=512; d.symbolicSampleSize=kSample32; d.numOutputs=1; d.outputs=&ab; d.inputEvents=&in; d.outputEvents=&out; d.inputParameterChanges=&pc;
   if(b==0){int32 i,q; pc.addParameterData(20,i)->addPoint(0,1.0,q);} if(b==2||b==30){Event e={}; e.sampleOffset=100; if(b==2){e.type=Event::kNoteOnEvent;e.noteOn.pitch=48;e.noteOn.velocity=.8f;}else{e.type=Event::kNoteOffEvent;e.noteOff.pitch=48;} in.addEvent(e);}
   ap->process(d); for(int i=0;i<out.getEventCount();i++){Event e; out.getEvent(i,e); if(e.type==Event::kNoteOnEvent){on++;pos.push_back(b*512+e.sampleOffset);} if(e.type==Event::kNoteOffEvent)off++;} }
  printf("chord out on %d off %d at",on,off); for(int x:pos)printf(" %d",x-1124); puts("");
  FUnknownPtr<IMidiMapping> mm(c2); ParamID id=0; int mr=mm->getMidiControllerAssignment(0,3,21,id); printf("cc21 map %d id %u (3021)\n",mr,id); ap->setProcessing(false); c2->setActive(false); }
 c->terminate(); c2->terminate(); puts("done"); }
