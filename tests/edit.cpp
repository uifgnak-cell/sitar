// 音符編集・MIDIラーン・MIDI出力の試験
#include "../core/ui.h"
#include <time.h>
#include <vector>
#include <string>
using namespace st; static double T(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
int ok=0,bad=0;
#define CK(x) do{if(x)ok++;else{bad++;printf("NG %d %s\n",__LINE__,#x);}}while(0)
int main(int c,char**v){int w=atoi(v[1]),h=atoi(v[2]);Core*k=new Core;k->e.prepare(48000);Plat p;p.nowMs=T;p.android=atoi(v[3]);p.plugin=c>5;p.openFile=[](void*){};p.saveFile=[](void*,const char*,const char*,const unsigned char*,int){};App*a=new App(k,p);std::vector<Col>px(w*h);static float L[512],R[512];auto run=[&](double s){for(int n=s*48000;n>0;n-=512)k->process(L,R,512);};
 auto fr=[&]{a->tick();a->draw(px.data(),w,h,w);};auto shot=[&](const char*n){a->msgT=-1e9;fr();std::string f=std::string("/tmp/")+v[4]+n+".ppm";FILE*o=fopen(f.c_str(),"wb");fprintf(o,"P6 %d %d 255\n",w,h);for(Col q:px){unsigned char b[3]={(unsigned char)(q>>16),(unsigned char)(q>>8),(unsigned char)q};fwrite(b,1,3,o);}fclose(o);};
 auto tap=[&](ZoneT t,int A,int B){for(int i=a->zones.n-1;i>=0;i--){Zone z=a->zones[i];if(z.t==t&&z.a==A&&z.b==B){float x=(z.x+z.w/2)*a->ctl,y=(z.y+z.h/2)*a->ctl;a->down(0,x,y);a->up(0);fr();run(.02);return;}}printf("zone? %d %d %d\n",t,A,B);bad++;};
 auto drag=[&](double t0,int n0,double t1,int n1,float dx=0){float s=a->ctl,rh=a->rowH();float x0=a->tx(t0)+dx,y0=a->py(n0)+rh/2,x1=a->tx(t1)+dx,y1=a->py(n1)+rh/2;a->down(0,x0*s,y0*s);for(int i=1;i<=8;i++)a->moveTo(0,(x0+(x1-x0)*i/8)*s,(y0+(y1-y0)*i/8)*s);a->up(0);fr();run(.02);};
 fr();
 // 録音に似た曲: ベンド付きの音と別の音
 Song s;s.reset(100);s.addTrack("録音 1",true,true);auto E=[&](int t,int st,int d,int q){s.ev.push(Ev{t,(unsigned char)st,(unsigned char)d,(unsigned char)q,0});};E(0,0xB0,101,0);E(0,0xB0,100,0);E(0,0xB0,6,12);E(960,0xE0,0,64);E(960,0x90,60,100);for(int i=1;i<=8;i++)E(1200+i*60,0xE0,0,64+i);for(int i=1;i<=8;i++)E(1800+i*60,0xE0,0,72-i);E(2400,0x80,60,0);E(2880,0x90,64,90);E(3360,0x80,64,0);s.sort();Vec<unsigned char>m;s.save(m,1,false,"t");a->fileOpened(m.d,m.n,"t.mid");run(.05);fr();
 tap(Z_BTN,A_EDIT,0);CK(a->edit&&a->en.n==2);shot("a");
 int ev0=a->song.ev.n; drag(1440,60,2400,62); CK(a->en.n==2); CK(a->en[0].tick==1920&&a->en[0].n==62&&a->en[0].len==1440);
 {int b=0;for(int i=0;i<a->song.ev.n;i++)if((a->song.ev[i].st&0xF0)==0xE0){if(!b)CK(a->song.ev[i].tick==1920);b++;}CK(b==17);CK(a->song.ev.n==ev0);}
 drag(3360,64,3840,64,-3); CK(a->en[1].len==960);                       // 長さ
 tap(Z_BTN,A_ETOOL,1); drag(4800,67,4800,67); CK(a->en.n==3&&a->en[2].tick==4800&&a->en[2].n==67); // 描く
 a->eTop=30; fr(); drag(6000,24,6000,24); CK(a->en.n==4&&a->en[3].n==24);
 a->scrollToNotes();fr(); tap(Z_BTN,A_ETOOL,2); drag(3000,64,3000,64); if(a->en.n!=3){bool e;printf("n %d top %.1f x %.0f y %.0f at %d gy %.0f %.0f\n",a->en.n,a->eTop,a->tx(3000),a->py(64),a->noteAt(a->tx(3000),a->py(64)+9,e),a->gy0,a->gy1);} CK(a->en.n==3);
 tap(Z_BTN,A_EUNDO,0); CK(a->en.n==4); tap(Z_BTN,A_EREDO,0); CK(a->en.n==3); for(int i=0;i<4;i++) tap(Z_BTN,A_EUNDO,0); CK(a->en.n==2); 
 tap(Z_BTN,A_EUNDO,0); CK(a->song.ev.n==ev0&&a->en[0].tick==960); for(int i=0;i<4;i++) tap(Z_BTN,A_EREDO,0);
 {int b=0;for(int i=0;i<a->song.ev.n;i++)b+=(a->song.ev[i].st&0xF0)==0xE0;CK(b==17);}
 tap(Z_BTN,A_ETOOL,0); drag(1100,70,5600,61); int sel=0;for(int i=0;i<a->en.n;i++)sel+=a->en[i].sel;CK(sel==3); shot("b");
 {double t0[3];for(int i=0;i<3;i++)t0[i]=a->en[i].tick; drag(4900,67,5860,65); bool g=true;for(int i=0;i<3;i++)g=g&&a->en[i].tick==t0[i]+960;CK(g);}
 {Zone z;for(int i=0;i<a->zones.n;i++)if(a->zones[i].t==Z_EVEL)z=a->zones[i];a->down(0,(z.x+z.w*.5f)*a->ctl,(z.y+5)*a->ctl);a->up(0);fr();CK(a->en[0].v>60&&a->en[0].v<68);}
 a->editKey(0);CK(a->en.n==1);fr(); a->down(0,300*a->ctl,200*a->ctl);a->down(1,400*a->ctl,200*a->ctl);float z0=a->eZoom;a->moveTo(1,500*a->ctl,220*a->ctl);CK(a->eZoom>z0*1.8f);a->up(0);a->up(1);fr();
 tap(Z_BTN,A_EDIT,0);CK(!a->edit); tap(Z_BTN,A_PLAY,0);run(.5);tap(Z_BTN,A_PLAY,0);
 // 空の曲から描く
 tap(Z_BTN,A_NEW,0);tap(Z_BTN,A_EDIT,0);CK(a->song.tr.n==1&&a->eTool==1);drag(0,65,0,65);CK(a->song.tr[0].notes==1);tap(Z_BTN,A_EDIT,0);
 // MIDIラーン
 tap(Z_BTN,A_TAB,0);tap(Z_BTN,A_LEARN,0);tap(Z_KNOB,P_JAWARI,0);unsigned char q[3]={0xB3,21,127};a->gotMidi(q,3);run(.02);fr();CK(k->ccMap[21]==P_JAWARI);tap(Z_KNOB,P_REVERB,0);q[1]=22;a->gotMidi(q,3);run(.02);fr();shot("c");tap(Z_BTN,A_LEARN,0);q[1]=21;q[2]=0;a->gotMidi(q,3);run(.02);CK(a->P(P_JAWARI)==0);q[2]=127;a->gotMidi(q,3);run(.02);CK(a->P(P_JAWARI)==100);
 Vec<unsigned char>st1;a->saveState(st1);App*b=new App(new Core,p);b->loadState(st1.d,st1.n);CK(b->core->ccMap[21]==P_JAWARI&&b->core->ccMap[22]==P_REVERB&&b->core->ccMap[23]==-1);
 // 出力: 位置と止め忘れ
 k->sendOut=true;run(.05);OutMsg o;while(k->out.pop(o)){}double n0=k->now;k->e.p[P_STRUMTIME]=40;a->padOn(0,.9f);run(.3);a->padOff();run(.05);int on=0,off=0;double last=-1;while(k->out.pop(o))if((o.st&0xF0)==0x90){on++;CK(o.src==0);CK(o.t-n0>last);last=o.t-n0;}else off++;CK(on==5&&off==5);CK(fabs(last-1920)<2);
 a->fileOpened(m.d,m.n,"t.mid");run(.02);k->ui.push(mk(C_PLAY));run(1);k->ui.push(mk(C_STOP));run(.05);on=off=0;while(k->out.pop(o)){if((o.st&0xF0)==0x90){on++;CK(o.src==2);}if((o.st&0xF0)==0x80)off++;}CK(on==1&&off==1);
 fr();tap(Z_BTN,A_TAB,3);shot("d");tap(Z_BTN,A_TAB,2);shot("e");
 // 1本指コードと種類の連動
 tap(Z_BTN,A_TAB,1);tap(Z_PAD,1,0);tap(Z_BTN,A_TOGGLE,P_CHORDMODE);CK(a->P(P_CHORDMODE)==1&&a->P(P_CHORDTYPE)==CH_MIN);auto one=[&](std::vector<int> want){run(.3);while(k->out.pop(o)){}k->ui.push(mk(C_NOTE,50,0,32,.8f));run(.2);std::vector<int> g;while(k->out.pop(o))if((o.st&0xF0)==0x90)g.push_back(o.d1);k->ui.push(mk(C_NOTEOFF,50,0,32));run(.1);CK(g==want);};
 one({50,57,62,65,69});tap(Z_CHOICE,1001,CH_M7);CK(a->P(P_CHORDTYPE)==CH_M7);one({50,57,61,66,69});tap(Z_PAD,0,0);CK(a->P(P_CHORDTYPE)==CH_MAJ);one({50,57,62,66,69});shot("f");
 
 // BPM の数値入力
 if(p.plugin){a->core->followHost=true;fr();tap(Z_TEMPO,0,0);CK(a->menu==M_NONE);a->core->followHost=false;fr();}
 a->setTempo(100);fr();tap(Z_TEMPO,0,0);CK(a->menu==M_BPM&&!strcmp(a->bpmTxt,"100"));for(int q:{0,1,2,9,4,5})tap(Z_BTN,A_BPMKEY,q);CK(!strcmp(a->bpmTxt,"123.5"));shot("g");tap(Z_BTN,A_BPMKEY,12);run(.02);CK(a->menu==M_NONE&&a->tempo==123.5f&&fabsf(k->bpm()-123.5f)<.01f);
 tap(Z_TEMPO,0,0);for(char q:{'9','9','9'})a->typing(q);a->typing(13);CK(a->menu==M_BPM&&a->tempo==123.5f);a->typing('8');a->typing('7');a->typing(8);a->typing('5');a->typing(13);CK(a->tempo==85&&a->menu==M_NONE);
 fr();tap(Z_TEMPO,0,0);a->typing('5');a->typing(27);CK(a->tempo==85&&a->menu==M_NONE);a->setTempo(97.3f);fr();tap(Z_TEMPO,0,0);CK(!strcmp(a->bpmTxt,"97.3"));tap(Z_BTN,A_BPMKEY,12);CK(a->tempo==97.3f);tap(Z_TEMPO,0,0);a->typing(8);a->typing(13);CK(a->menu==M_BPM);tap(Z_POPBG,0,0);
 a->menu=M_NONE;fr();{Zone z;for(int i=0;i<a->zones.n;i++)if(a->zones[i].t==Z_TEMPO)z=a->zones[i];float s=a->ctl;a->down(0,(z.x+40)*s,(z.y+25)*s);a->moveTo(0,(z.x+42)*s,(z.y+25)*s);CK(a->tempo==97.3f);a->moveTo(0,(z.x+90)*s,(z.y+25)*s);a->up(0);CK(a->tempo==117&&a->menu==M_NONE);}
 {Vec<unsigned char>mm;a->setTempo(131.5f);a->fileOpened(m.d,m.n,"t.mid");a->setTempo(131.5f);a->song.save(mm,a->tempo/a->song.tempo[0].bpm,true,"t");Song q;q.load(mm.d,mm.n);CK(fabsf(q.tempo[0].bpm-131.5f)<.02f);}
 printf("ok %d bad %d\n",ok,bad);return bad;}
