#include "../core/engine.h"
#include <time.h>
#include <vector>
using namespace st;
int main(int c,char**v){ // note jaw vel sec out
  static Engine e; float fs=48000; int note=atoi(v[1]); e.p[P_JAWARI]=atof(v[2]); float vel=atof(v[3]),sec=atof(v[4]);
  if(c>6)e.p[P_TARAF]=atof(v[6]); if(c>7) e.p[P_BODY]=atof(v[7]); e.p[P_REVERB]=0; e.p[P_NOISE]=c>8?atof(v[8]):35;
  e.prepare(fs); int n=sec*fs; std::vector<float>L(n),R(n);
  clock_t t=clock(); e.noteOn(note,vel,0); e.render(L.data(),R.data(),n);
  double s=(clock()-t)/(double)CLOCKS_PER_SEC; float pk=0; for(float x:L)pk=fmax(pk,fabs(x));
  fprintf(stderr,"note %d jaw %s peak %.4f cpu %.2f%% rt\n",note,v[2],pk,s/sec*100);
  FILE*f=fopen(v[5],"wb");fwrite(L.data(),4,n,f);fclose(f);}
