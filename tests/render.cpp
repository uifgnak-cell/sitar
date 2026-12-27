// 使い方: render 入力.mid 出力.wav [プリセット番号]
#include "../core/core.h"
using namespace st;
int main(int c,char**v){ FILE*f=fopen(v[1],"rb"); static unsigned char b[1<<22]; int n=fread(b,1,sizeof b,f); fclose(f); Song s; const char*e=s.load(b,n); if(e){puts(e);return 1;} Core k; if(c>3) applyPreset(atoi(v[3]),k.e.p); RenderJob j; j.begin(s,1,k.e.p,48000); while(!j.step(100)); float pk=0; for(int i=0;i<j.pcm.n;i++) pk=tmax(pk,fabsf(j.pcm[i])); printf("元の最大値 %.2f\n",pk); Vec<unsigned char> o; makeWav(j.pcm,48000,24,true,o); f=fopen(v[2],"wb"); fwrite(o.d,1,o.n,f); fclose(f); printf("%d音 %.1f秒\n",s.tr[0].notes,j.pcm.n/96000.); j.end(); }
