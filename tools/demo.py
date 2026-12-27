# デモ曲(オリジナル)。ゆっくりした独奏 → ジャーラー → コード伴奏
import mido
mf=mido.MidiFile(ticks_per_beat=480);t0=mido.MidiTrack();mf.tracks.append(t0);t0.append(mido.MetaMessage('set_tempo',tempo=mido.bpm2tempo(96)))
def track(name,ch):
    t=mido.MidiTrack();mf.tracks.append(t);t.append(mido.MetaMessage('track_name',name=name));ev=[]
    for c,v in((101,0),(100,0),(6,12)):ev.append((0,0,mido.Message('control_change',channel=ch,control=c,value=v)))
    return t,ev
def end(t,ev):
    ev.sort(key=lambda e:(e[0],e[1]));p=0
    for b,_,m in ev:
        k=round(b*480);t.append(m.copy(time=max(0,k-p)));p=max(p,k)
def note(ev,ch,b,n,l,v):ev.append((b,2,mido.Message('note_on',channel=ch,note=n,velocity=v)));ev.append((b+l,0,mido.Message('note_off',channel=ch,note=n)))
def bend(ev,ch,b0,b1,s0,s1):
    for i in range(17):
        x=i/16;s=s0+(s1-s0)*(3*x*x-2*x**3);ev.append((b0+(b1-b0)*x,1,mido.Message('pitchwheel',channel=ch,pitch=round(s/12*8191))))
A,a=track('melody',0);C,c=track('chikari',1);H,h=track('chords',2)
note(c,1,0,26,.1,85)
b=1.5 # 音, 長さ, 強さ, ベンド[(開始,終了,半音0,半音1)]
for n,l,v,bs in[(59,1,80,[]),(62,1,84,[]),(64,3,100,[(1,1.4,0,2),(2,2.5,2,0)]),(66,1,90,[]),(64,.5,80,[]),(62,2.5,96,[(.6,1.0,0,2),(1.5,1.9,2,0)]),(59,1,84,[]),(60,3,104,[]),
 (64,.5,86,[]),(66,.5,88,[]),(67,2.5,104,[(.8,1.2,0,2),(1.6,2.1,2,0)]),(69,1,92,[]),(71,2,104,[(.3,.8,0,1),(1.3,1.8,1,0)]),(67,1,88,[]),(66,.5,84,[]),(64,1.5,96,[(.4,.7,0,2),(.9,1.2,2,0)]),(62,1,86,[]),(60,3,104,[])]:
    note(a,0,b,n,l*.97,v)
    for s,e,x,y in bs:bend(a,0,b+s,b+e,x,y)
    if l>=2.5:note(c,1,b+l-.8,24,.1,62)
    b+=l
b=round(b)+0.0
for bar,m in enumerate([60,64,66,67,71,72,71,67,66,64,62,64,60,60]):   # ジャーラー
    for r in range(2):
        note(a,0,b,m,.24,108 if r==0 else 88)
        for k in(1,2,3):note(c,1,b+k*.25,24,.1,74 if k==1 else 58)
        b+=1
for root,t in[(48,(0,7,12,16,19)),(45,(0,7,12,15,19)),(41,(0,7,12,16,19)),(43,(0,7,10,16,19)),(48,(0,7,12,16,19))]:
    last=root==48 and b>65
    pat=[(0,0,108),(1,0,88),(1.5,1,78),(2.5,1,80),(3,0,92),(3.5,1,76)] if not last else [(0,0,112)]
    for i,(o,up,v) in enumerate(pat):
        ns=[root+x for x in t];ns=ns[::-1] if up else ns;nx=pat[i+1][0] if i+1<len(pat) else(4 if not last else 6)
        for k,n in enumerate(ns):note(h,2,b+o+k*(.05 if last else .012),n,nx-o-k*.012-.02 if not last else 5,int(v*.8)-3*k)
    b+=4
note(c,1,b-1,26,.1,90)
for t,e in((A,a),(C,c),(H,h)):end(t,e)
mf.save('dist/demo.mid')
