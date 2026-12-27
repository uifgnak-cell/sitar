import pedalboard,numpy as np,mido,sys
p=pedalboard.load_plugin(sys.argv[1]); print(p.name,p.is_instrument,len(p.parameters),list(p.parameters)[:6])
f=lambda t,m:mido.Message.from_bytes(m,time=t)
a=p([f(0.0,[0x90,60,100]),f(.5,[0xE0,127,127]),f(1.0,[0x80,60,0]),f(1.0,[0xE0,0,64]),f(1.2,[0x90,24,100]),f(1.5,[0x90,67,90]),f(2,[0x80,67,0])],duration=3,sample_rate=44100,num_channels=2)
print(a.shape,[round(float(np.abs(a[:,int(t*44100):int((t+.1)*44100)]).max()),3) for t in(0,.5,1.2,1.5,2.8)])
def pk(x):
    S=np.abs(np.fft.rfft(x*np.hanning(len(x)),1<<18));fr=np.fft.rfftfreq(1<<18,1/44100);m=(fr>230)&(fr<330);return fr[m][S[m].argmax()]
print('bend',pk(a[0,int(.1*44100):int(.45*44100)]),'->',pk(a[0,int(.6*44100):int(.98*44100)]),'expect 261.6 -> 293.7')
print({k:str(getattr(p,k)) for k in list(p.parameters)[:4]})
