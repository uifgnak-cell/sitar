import sys,numpy as np
fs=48000
for a in sys.argv[2:]:
    x=np.fromfile(a,np.float32);f0=float(sys.argv[1]); out=[]
    for t in(.05,.2,.5,1,2,3.5):
        i=int(t*fs);n=16384
        if i+n>len(x):break
        S=np.abs(np.fft.rfft(x[i:i+n]*np.hanning(n),1<<18));f=np.fft.rfftfreq(1<<18,1/fs)
        r=np.sqrt(np.mean(x[i:i+n]**2)); cen=(S**2*f).sum()/(S**2).sum(); band=[10*np.log10((S[(f>=lo)&(f<hi)]**2).sum()/(S**2).sum()+1e-9) for lo,hi in((0,500),(500,1500),(1500,4000),(4000,9000),(9000,20000))]
        m=(f>f0*.94)&(f<f0*1.06);p=f[m][S[m].argmax()]
        out.append(f"  t={t:<4} rms={20*np.log10(r+1e-9):6.1f} cen={cen:6.0f} cents={1200*np.log2(p/f0):+5.1f} bands="+" ".join(f"{b:6.1f}" for b in band))
    print(a);print("\n".join(out))
