// DAW の代わりに VST3 を読み込み、つまみの順番・CC の割り当て・クイックコントロール・MIDI 出力・状態保存を確かめる (Linux / Windows)
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/common/memorystream.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "pluginterfaces/vst/ivstrepresentation.h"
#include <string>
#include <cmath>
#include <cstdio>
using namespace Steinberg; using namespace Steinberg::Vst; int ok=0,bad=0;
#define CK(x) do{if(x)ok++;else{bad++;printf("NG %d %s\n",__LINE__,#x);}}while(0)
int main(int,char**a){std::string er;auto m=VST3::Hosting::Module::create(a[1],er);if(!m){puts(er.c_str());return 1;}auto f=m->getFactory();HostApplication app;
 auto c=f.createInstance<IComponent>(f.classInfos()[0].ID());CK(c->initialize(&app)==kResultOk);FUnknownPtr<IEditController>ec(c);FUnknownPtr<IAudioProcessor>ap(c);FUnknownPtr<IMidiMapping>mm(c);FUnknownPtr<IXmlRepresentationController>xr(c);CK(ec&&ap&&mm&&xr);
 const int first[8]={1,2,3,4,7,8,11,0};int vis=0;for(int i=0;i<ec->getParameterCount();i++){ParameterInfo pi;ec->getParameterInfo(i,pi);if(i<8)CK((int)pi.id==first[i]);if(!(pi.flags&ParameterInfo::kIsHidden)){vis++;CK(pi.flags&ParameterInfo::kCanAutomate);}else CK(!(pi.flags&ParameterInfo::kCanAutomate));}CK(vis==26);
 if(xr){RepresentationInfo ri((char8*)"",(char8*)GENERIC_8_CELLS,(char8*)"1.0");MemoryStream x;CK(xr->getXmlRepresentationStream(ri,&x)==kResultTrue);std::string s(x.getData(),(size_t)x.getSize());CK(s.find("parameterID=\"1\"")!=std::string::npos);FILE*o=fopen("rep.xml","wb");if(o){fwrite(s.data(),1,s.size(),o);fclose(o);}}
 // 機種を状態で指定して CC を送る。2 LK 3 XL2 4 XL3 5 LC1 6 LC3
 auto setDev=[&](int d){MemoryStream s;c->getState(&s);std::string t(s.getData(),(size_t)s.getSize());size_t k=t.find("ui_dev=");CK(k!=std::string::npos);t[k+7]=(char)('0'+d);MemoryStream u((void*)t.data(),(TSize)t.size());CK(c->setState(&u)==kResultOk);};
 ProcessSetup ps{kRealtime,kSample32,512,48000};ap->setupProcessing(ps);c->activateBus(kAudio,kOutput,0,true);c->activateBus(kEvent,kInput,0,true);c->activateBus(kEvent,kOutput,0,true);c->setActive(true);ap->setProcessing(true);static float L[512],R[512];float*ch[2]={L,R};int on=0,off=0;float pk=0;
 auto run=[&](int ch_,int cc,double v,int note,bool dn,int blocks){for(int b=0;b<blocks;b++){ParameterChanges pc;EventList in,out;AudioBusBuffers ab;ab.numChannels=2;ab.channelBuffers32=ch;ProcessData d;d.numSamples=512;d.symbolicSampleSize=kSample32;d.numOutputs=1;d.outputs=&ab;d.inputEvents=&in;d.outputEvents=&out;d.inputParameterChanges=&pc;if(!b&&cc>=0){ParamID id=0;CK(mm->getMidiControllerAssignment(0,(int16)ch_,(CtrlNumber)cc,id)==kResultTrue);int32 i,q;pc.addParameterData(id,i)->addPoint(10,v,q);}if(!b&&note>=0){Event e={};e.sampleOffset=5;if(dn){e.type=Event::kNoteOnEvent;e.noteOn.pitch=(int16)note;e.noteOn.channel=(int16)ch_;e.noteOn.velocity=.8f;}else{e.type=Event::kNoteOffEvent;e.noteOff.pitch=(int16)note;e.noteOff.channel=(int16)ch_;}in.addEvent(e);}ap->process(d);for(float x:L)pk=std::fmax(pk,std::fabs(x));for(int i=0;i<out.getEventCount();i++){Event e;out.getEvent(i,e);on+=e.type==Event::kNoteOnEvent;off+=e.type==Event::kNoteOffEvent;}}};
 auto val=[&](const char*key){MemoryStream s;c->getState(&s);std::string t(s.getData(),(size_t)s.getSize());size_t k=t.find(std::string("\n")+key+"=");if(!t.compare(8,strlen(key)+1,std::string(key)+"="))k=7;return k==std::string::npos?-999.:atof(t.c_str()+k+strlen(key)+2);};
 setDev(2);run(0,21,1,-1,0,1);CK(val("jawari")==100);run(0,28,0,-1,0,1);CK(val("volume")==-40);run(0,79,1,-1,0,1);CK(val("volume")==6);run(0,75,1,-1,0,1);CK(val("width")==100);
 on=off=0;pk=0;run(9,-1,0,40,true,20);CK(on==5&&pk>.01f);run(9,-1,0,40,false,20);CK(off==on);printf("pad chord on %d off %d peak %.2f\n",on,off,pk);
 setDev(3);run(0,77,0,-1,0,1);CK(val("volume")==-40);run(0,13,0,-1,0,1);CK(val("jawari")==0);run(0,49,1,-1,0,1);CK(val("bend")==12);
 setDev(4);run(15,5,1,-1,0,1);CK(val("volume")==6);run(15,6,1,-1,0,1);CK(val("taraf")==100);run(0,6,0,-1,0,1);CK(val("taraf")==0);run(15,21,1,-1,0,1);CK(val("root")==11);on=0;run(15,37,1,-1,0,12);CK(on>0);run(15,37,0,-1,0,4);
 setDev(5);run(0,41,1,-1,0,1);CK(val("release")==100);setDev(6);run(15,13,1,-1,0,1);CK(val("jawari")==100);run(15,28,0,-1,0,1);CK(val("strumtime")==0);on=0;run(15,37,1,-1,0,12);CK(on>0);run(15,37,0,-1,0,4);
 setDev(1);run(0,21,0,-1,0,1);CK(val("jawari")==100);ap->setProcessing(false);c->setActive(false);ec=nullptr;c->terminate();printf("ok %d bad %d\n",ok,bad);return bad;}
