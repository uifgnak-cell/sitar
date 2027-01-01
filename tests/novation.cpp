// Novation の自動割り当て、MIDIラーンとの優先順位、状態の保存、画面の試験
#include "../core/ui.h"
#include <time.h>
#include <vector>
#include <string>
using namespace st; static double T(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
int ok=0,bad=0,found=0; static int ed[3]; static std::vector<unsigned char> dragged;
#define CK(x) do{if(x)ok++;else{bad++;printf("NG %d %s\n",__LINE__,#x);}}while(0)
int main(int c,char**v){int w=atoi(v[1]),h=atoi(v[2]);bool plug=atoi(v[3]);
 const char* nm[][2]={{"Launchkey MK4 49 MIDI","1"},{"LKMK3 MIDI","1"},{"Launchkey Mini MK3","1"},{"MIDIIN2 (LKMK3 MIDI)","1"},{"Launch Control XL","2"},{"Launch Control XL MK2","2"},{"LCXL3 1 MIDI","3"},{"Launch Control XL 3","3"},{"Launch Control","4"},{"LC3 1 MIDI","5"},{"LC3","5"},{"Launch Control MK3","5"},{"LCXL3 In","3"},{"Launch Control 3 MIDI","5"},{"Launchpad Mini MK3","0"},{"USB MIDI キーボード","0"},{"","0"}};
 for(auto&n:nm)CK(devOf(n[0])==atoi(n[1]));
 // 1 機種の中で 同じ CC・同じつまみが 重ならない。全つまみの行き先が正しい範囲
 for(int d=1;d<DV_COUNT;d++){int use[200]={0},n=0;for(int k=0;k<128;k++){int r=devCC(d,k);if(r<0)continue;n++;CK(r<P_COUNT||(r>=100&&r<116));use[r]++;}for(int i=0;i<200;i++)CK(use[i]<=(d==DV_LK&&i==P_VOLUME?2:1));printf("%s: %d\n",kDevNames[d],n);}
 {bool s[P_COUNT]={};for(int i=0;i<P_COUNT;i++)s[(int)kShowOrder[i]]=true;for(bool b:s)CK(b);for(int i=0;i<8;i++)CK(kShowOrder[i]==kMain8[i]);}
 Core*k=new Core;k->e.prepare(48000);Plat p;p.nowMs=T;p.plugin=plug;p.devScan=[](void*){return found;};p.openFile=[](void*){};p.saveFile=[](void*,const char*,const char*,const unsigned char*,int){};p.paramEdit=[](void*,int,int ph,float){ed[ph]++;};p.dragFile=[](void*,const char*,const unsigned char*d,int n){dragged.assign(d,d+n);return true;};
 App*a=new App(k,p);std::vector<Col>px(w*h);static float L[512],R[512];float pk=0;auto run=[&](double s){pk=0;for(int n=s*48000;n>0;n-=512){k->process(L,R,512);for(float x:L)pk=fmaxf(pk,fabsf(x));}};auto fr=[&]{a->tick();a->draw(px.data(),w,h,w);};
 auto shot=[&](const char*n){fr();std::string f=std::string("/tmp/nv_")+v[4]+n+".ppm";FILE*o=fopen(f.c_str(),"wb");fprintf(o,"P6 %d %d 255\n",w,h);for(Col q:px){unsigned char b[3]={(unsigned char)(q>>16),(unsigned char)(q>>8),(unsigned char)q};fwrite(b,1,3,o);}fclose(o);};
 auto send=[&](int dev,int s,int d1,int d2){unsigned char m[3]={(unsigned char)s,(unsigned char)d1,(unsigned char)d2};if(plug)k->midiMsg(s,d1,d2,16,false);else a->gotMidi(m,3,dev);run(.02);a->tick();};
 auto near=[&](int id,float n){return fabsf(paramNorm(id,a->P(id))-n)<(kParams[id].steps?.51f/kParams[id].steps+.01f:.01f);};
 fr();float j0=a->P(P_JAWARI);send(0,0xB0,21,127);CK(a->P(P_JAWARI)==j0);                    // 機器がないときは動かない
 // 全機種・全 CC を実際に流す
 for(int d=1;d<DV_COUNT;d++){found=1<<d;a->scanDev();int ch=d==DV_XL3||d==DV_LC3?15:0;for(int q=0;q<120;q++){int r=devCC(d,q);if(r<0||r>=100)continue;for(int z:{0,127,64}){send(d,0xB0|ch,q,z);CK(near(r,z/127.f));}}}
 setbuf(stdout,0);for(int i=0;i<P_COUNT;i++)storef(k->e.p[i],kParams[i].def);a->tick();
 // パッドとボタン
 found=1<<DV_LK;a->scanDev();send(1,0x99,40,100);CK(k->btnPad==0&&k->cho.on);run(.3);CK(pk>.01f);a->tick();CK(a->padLit==0);send(1,0x89,40,0);CK(!k->cho.on&&k->btnPad==-1);send(1,0x99,51,100);CK(k->btnPad==7);send(1,0x99,51,0);CK(!k->cho.on);send(1,0x99,38,90);CK(a->P(P_PATTERN)==2);send(1,0x99,47,90);CK(a->P(P_CHORDMODE)>.5f);send(1,0x89,47,0);send(1,0x99,47,90);CK(a->P(P_CHORDMODE)<.5f);
 send(1,0x90,40,100);CK(k->btnPad==-1&&!k->cho.on);send(1,0x80,40,0);                     // 鍵盤 (ch1) の同じ音は普通に鳴る
 found=1<<DV_XL3;a->scanDev();send(3,0xBF,38,127);CK(k->btnPad==1);send(3,0xBF,38,0);CK(!k->cho.on);send(3,0xBF,6,127);CK(a->P(P_TARAF)==100);
 found=1<<DV_XL2;a->scanDev();send(2,0x90,57,127);if(plug)CK(k->btnPad==-1);else CK(k->btnPad==4);send(2,0x80,57,0);
 // 2 台のとき: チャンネルで見分ける
 CK(devPick(1<<DV_LK|1<<DV_XL3,0,21)==P_JAWARI);CK(devPick(1<<DV_LK|1<<DV_XL3,15,21)==P_ROOT);CK(devPick(1<<DV_XL3,0,21)==P_ROOT);
 // Launchkey MK3 + Launch Control 3: 24 個のつまみが重ならない
 {int m=1<<DV_LK|1<<DV_LC3;bool s[P_COUNT]={};for(int q=21;q<29;q++){int r=devPick(m,0,q);CK(r>=0&&!s[r]);s[r]=true;}for(int q=13;q<29;q++){int r=devPick(m,15,q);CK(r>=0&&!s[r]);s[r]=true;CK(devPick(m,0,q,true)==r);}
  found=m;a->scanDev();CK(!k->flat);send(5,0xBF,21,127);CK(a->P(P_ROOT)==11);send(5,0xBF,13,127);CK(a->P(P_RELEASE)==100);storef(k->e.p[P_JAWARI],0);send(1,0xB0,21,127);CK(a->P(P_JAWARI)==100&&a->P(P_ROOT)==11);send(5,0xBF,40,127);CK(k->btnPad==3);send(5,0xBF,40,0);CK(!k->cho.on);a->tab=3;shot("pair");a->tab=0;a->setLearn(true);shot("pairlearn");a->setLearn(false);
  if(plug){send(5,0xB0,14,0);CK(k->flat);send(5,0xB0,21,0);CK(a->P(P_ROOT)==0);k->flat=false;}}
 // Launchkey MK3 + Launch Control XL 3: XL 3 だけで全部のつまみに届き、重なる CC 21〜28 も送り主どおりに働く
 {int m=1<<DV_LK|1<<DV_XL3;bool s[P_COUNT]={};for(int q=5;q<37;q++){int r=devPick(m,15,q);if(r>=0&&r<100){CK(!s[r]);s[r]=true;CK(devPick(m,0,q,true)==r);}}for(bool b:s)CK(b);for(int q=21;q<29;q++)CK(devPick(m,0,q)==kMain8[q-21]);for(int q=71;q<80;q++)for(int f:{0,1})CK(devPick(m,0,q,f)==devCC(DV_LK,q));
  found=m;a->scanDev();k->flat=false;send(3,0xBF,21,127);CK(a->P(P_ROOT)==11);storef(k->e.p[P_JAWARI],0);send(1,0xB0,21,127);CK(a->P(P_JAWARI)==100&&a->P(P_ROOT)==11);send(3,0xBF,7,127);CK(a->P(P_CHIKARI)==100);send(3,0xBF,42,127);CK(k->btnPad==5);send(3,0xBF,42,0);CK(!k->cho.on);send(1,0x99,43,100);CK(k->btnPad==3);send(1,0x89,43,0);send(3,0xBF,46,127);CK(a->P(P_PATTERN)==1);a->tab=3;shot("xl");a->tab=0;a->setLearn(true);shot("xllearn");a->setLearn(false);
  if(plug){send(3,0xB0,13,0);CK(k->flat);send(3,0xB0,21,0);CK(a->P(P_ROOT)==0);k->flat=false;}}
 // 自分で割り当てたものが優先。使わない設定
 found=1<<DV_LK;a->scanDev();k->ccMap[21]=P_REVERB;storef(k->e.p[P_JAWARI],50);send(1,0xB0,21,127);CK(a->P(P_REVERB)==100&&a->P(P_JAWARI)==50);k->ccMap[21]=-1;
 k->devSel=1;send(1,0xB0,21,0);CK(a->P(P_JAWARI)==50);Vec<unsigned char>st;k->devSel=3;a->saveState(st);k->devSel=0;CK(a->loadState(st.d,st.n)&&k->devSel==3);send(0,0xB0,77,0);CK(a->P(P_VOLUME)==-40);k->devSel=0;
 // DAW への通知は 始め・終わりが 1 回ずつ
 ed[0]=ed[1]=ed[2]=0;double t0=T();while(T()-t0<600)a->tick();ed[0]=ed[1]=ed[2]=0;for(int i=0;i<10;i++)send(1,0xB0,22,i*10);t0=T();while(T()-t0<600)a->tick();CK(ed[0]==1&&ed[2]==1&&ed[1]==10);
 // 書き出しボタンを引っぱる
 Song s;s.reset(100);s.addTrack("a");s.ev.push(Ev{0,0x90,60,90,0});s.ev.push(Ev{960,0x80,60,0,0});s.sort();Vec<unsigned char>m;s.save(m,1,false,"t");a->fileOpened(m.d,m.n,"てすと.mid");fr();for(int i=0;i<a->zones.n;i++)if(a->zones[i].t==Z_BTN&&a->zones[i].a==A_SMID){Zone z=a->zones[i];a->down(0,(z.x+20)*a->ctl,(z.y+9)*a->ctl);a->moveTo(0,(z.x+60)*a->ctl,(z.y+9)*a->ctl);break;}Song u;CK(dragged.size()>20&&!u.load(dragged.data(),(int)dragged.size())&&u.ev.n>=2);CK(!a->ptr[0].on);
 a->msgT=-1e9;shot("song");a->tab=3;shot("link");a->action(A_MENU,M_DEV*100,Zone{300,150,300,30,Z_BTN,0,0});shot("menu");a->menu=M_NONE;a->tab=0;a->setLearn(true);shot("learn");
 printf("ok %d bad %d\n",ok,bad);return bad;}
