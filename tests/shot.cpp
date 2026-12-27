#include "../core/ui.h"
#include <time.h>
#include <vector>
#include <string>
using namespace st;
static double T(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
static std::vector<unsigned char> saved; static std::string sname;
int main(int c,char**v){ int w=atoi(v[1]),h=atoi(v[2]); bool an=atoi(v[3]); Core* k=new Core; k->e.prepare(48000); Plat p; p.nowMs=T; p.android=an; p.saveFile=[](void*,const char*n,const char*,const unsigned char*d,int l){saved.assign(d,d+l);sname=n;}; p.openFile=[](void*){}; p.midiCount=[](void*,bool){return 2;}; p.midiName=[](void*,bool,int i,char*b,int n){snprintf(b,n,i?"USB MIDI キーボード":"loopMIDI Port");}; p.localIp=[](void*,char*b,int n){snprintf(b,n,"192.168.1.23");};
 App* a=new App(k,p); std::vector<Col> px(w*h); static float L[512],R[512]; auto run=[&](double s){for(int n=s*48000;n>0;n-=512)k->process(L,R,512);}; auto shot=[&](const char*n){a->tick();double t=T();a->draw(px.data(),w,h,w);fprintf(stderr,"%s draw %.1fms\n",n,T()-t);std::string f=std::string("/tmp/")+v[4]+n+".ppm";FILE*o=fopen(f.c_str(),"wb");fprintf(o,"P6 %d %d 255\n",w,h);for(Col q:px){unsigned char b[3]={(unsigned char)(q>>16),(unsigned char)(q>>8),(unsigned char)q};fwrite(b,1,3,o);}fclose(o);};
 auto center=[&](ZoneT t,int A,int B,float&x,float&y){for(int i=a->zones.n-1;i>=0;i--){Zone z=a->zones[i];if(z.t==t&&z.a==A&&z.b==B){x=(z.x+z.w/2)*a->ctl;y=(z.y+z.h/2)*a->ctl;return true;}}printf("zone not found %d %d %d\n",t,A,B);return false;}; auto tap=[&](ZoneT t,int A,int B){float x,y;if(center(t,A,B,x,y)){a->down(0,x,y);a->up(0);}a->tick();a->draw(px.data(),w,h,w);};
 shot("0"); float s=a->ctl; a->down(1,(a->fretX(7)-6)*s,(a->ny0+40)*s); a->moveTo(1,(a->fretX(7)-6)*s,(a->ny0+75)*s); run(.12); shot("neck"); a->up(1); run(.05);
 tap(Z_BTN,A_TAB,1); float x,y; center(Z_PAD,1,0,x,y); tap(Z_BTN,A_REC,0); run(.3); a->down(0,x,y); run(.4); shot("1"); a->up(0); run(.4); a->tick();
 for(int i=0;i<7;i++){a->key("ZXCVBNM"[i],true);run(.2);a->key("ZXCVBNM"[i],false);run(.05);a->tick();} tap(Z_BTN,A_PLAY,0); run(.1); a->tick(); tap(Z_BTN,A_VIEW,0); tap(Z_BTN,A_TAB,2); a->msgT=-1e9; shot("2"); printf("tracks %d notes %d\n",a->song.tr.n,a->song.tr.n?a->song.tr[0].notes:0);
 tap(Z_BTN,A_SMID,0); printf("saved %s %zu\n",sname.c_str(),saved.size()); auto mid=saved; a->fileOpened(mid.data(),mid.size(),"/x/テスト曲.mid"); a->tick();a->draw(px.data(),w,h,w); tap(Z_BTN,A_SWAV,0); int g=0; saved.clear(); while(a->job.active&&g++<4000)a->tick(); printf("wav %s %zu\n",sname.c_str(),saved.size()); a->draw(px.data(),w,h,w); FILE*o=fopen("/tmp/ui.wav","wb");fwrite(saved.data(),1,saved.size(),o);fclose(o);
 tap(Z_BTN,A_TAB,3); a->msgT=-1e9; shot("3"); tap(Z_BTN,A_TAB,0); tap(Z_BTN,A_MENU,M_PARAM*100+P_RAGA); shot("menu"); tap(Z_POPITEM,3,0); printf("raga %.0f\n",a->P(P_RAGA));
 Vec<unsigned char> st1; a->saveState(st1); App* b=new App(new Core,p); bool lo=b->loadState(st1.d,st1.n); printf("state %d load %d raga %.0f notes %d name %s\n",st1.n,lo,b->P(P_RAGA),b->song.ev.n==a->song.ev.n,b->songName);
}
