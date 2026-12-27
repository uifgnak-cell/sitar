#include "../core/core.h"
#include <vector>
#include <string>
using namespace st;
#define CK(x) do{ if(!(x)){printf("NG line %d: %s\n",__LINE__,#x);bad++;}else ok++; }while(0)
int ok=0,bad=0;
int main(int c,char**v){
  Core* k=new Core; k->e.prepare(48000); static float L[4800],R[4800]; auto run=[&](double s){float pk=0;for(int n=s*48000;n>0;n-=512){k->process(L,R,512);for(int i=0;i<512;i++)pk=fmaxf(pk,fabsf(L[i]));}return pk;};
  // 録音: 指の音 + コード + ベンド
  Song* s=new Song; s->reset(120); k->ui.push(mk(C_SONG,0,0,0,1,0,s)); k->ui.push(mk(C_REC,1)); 
  k->ui.push(mk(C_NOTE,60,0,32,.8f)); float pk=run(.5); CK(pk>.02&&pk<1); k->ui.push(mk(C_BEND,0,0,32,2.f)); run(.25); k->ui.push(mk(C_NOTEOFF,60,0,32)); 
  k->e.p[P_PATTERN]=2; k->ui.push(mk(C_CHORD,48,CH_MIN,0,.9f,7)); run(1); k->ui.push(mk(C_CHORDOFF,0,0,0,0,7)); run(.2); k->ui.push(mk(C_STOP)); run(.1);
  Song t; t.reset(120); t.addTrack("録音 1",true,true); for(int ch:{0,5}) for(auto p:{std::pair<int,int>{101,0},{100,0},{6,12}}) t.ev.push(Ev{0,(unsigned char)(0xB0|ch),(unsigned char)p.first,(unsigned char)p.second,0});
  RecMsg m; int on=0,off=0; while(k->rec.pop(m)){ t.ev.push(Ev{m.tick,m.st,m.d1,m.d2,0}); if((m.st&0xF0)==0x90)on++; if((m.st&0xF0)==0x80)off++; } t.sort();
  printf("rec on %d off %d events %d\n",on,off,t.ev.n); CK(on>10); CK(off==on);
  Vec<unsigned char> b; t.save(b,1.25f,true,"テスト"); FILE*f=fopen("/tmp/rec.mid","wb");fwrite(b.d,1,b.n,f);fclose(f);
  Song u; const char* er=u.load(b.d,b.n); CK(!er); CK(u.ev.n==t.ev.n); CK(u.tr.n==1&&!strcmp(u.tr[0].name,"録音 1")); CK(fabsf(u.tempo[0].bpm-150)<.01f); CK(!memcmp(u.ev.d,t.ev.d,sizeof(Ev)*t.ev.n));
  // 壊れたファイル
  Rng rg; for(int i=0;i<20000;i++){ std::vector<unsigned char> x(b.d,b.d+b.n); for(int j=0;j<4;j++) x[(rg.s>>3)%x.size()]=(unsigned char)(rg.next()*128+128); if(i%3==0) x.resize((rg.s>>5)%x.size()); rg.next(); Song w; w.load(x.data(),(int)x.size()); } CK(true);
  RenderJob j; j.begin(u,1,k->e.p,44100); while(!j.step(50)); CK(!j.failed); double sec=j.pcm.n/2/44100.; printf("render %.2fs song %.2fs\n",sec,u.seconds(u.endTick(),1)); CK(sec>u.seconds(u.endTick(),1));
  for(int bits:{16,24,32}){ Vec<unsigned char> w; CK(makeWav(j.pcm,44100,bits,true,w)); std::string fn="/tmp/t"+std::to_string(bits)+".wav"; f=fopen(fn.c_str(),"wb");fwrite(w.d,1,w.n,f);fclose(f);} j.end();
  // 位置の正確さ: 1拍ごとの音の立ち上がり
  Song g; g.reset(120); g.addTrack("a"); for(int i=0;i<4;i++){g.ev.push(Ev{i*960,0x90,60,110,0});g.ev.push(Ev{i*960+300,0x80,60,0,0});} g.sort(); float p2[P_COUNT]; memcpy(p2,k->e.p,sizeof p2); p2[P_REVERB]=0;p2[P_TARAF]=0;p2[P_RELEASE]=0; j.begin(g,1,p2,48000); while(!j.step(50));
  for(int i=1;i<4;i++){ float a=0,d=0; for(int q=0;q<480;q++){a+=fabsf(j.pcm[2*(i*24000-600+q)]);d+=fabsf(j.pcm[2*(i*24000+q)]);} CK(d>a*5); }
  j.end();
  // 最大発音での負荷と安定性
  for(int jw=0;jw<=100;jw+=25){ k->ui.push(mk(C_PANIC)); run(.5); k->e.p[P_JAWARI]=jw; k->e.p[P_PATTERN]=0; for(int i=0;i<12;i++) k->ui.push(mk(C_NOTE,30+i*6,0,32,1.f)); k->ui.push(mk(C_CHIK,0,0,0,1.f)); clock_t t0=clock(); float q=run(2); printf("jaw %d 12音同時 peak %.2f 負荷 %.1f%%\n",jw,q,(clock()-t0)*50./CLOCKS_PER_SEC); CK(q<=1.0f&&q>.05f); }
  k->ui.push(mk(C_PANIC)); run(25); CK(run(.2)<2e-3f);
  printf("ok %d bad %d\n",ok,bad); return bad; }
