# アプリのアイコン。古い計器 (クロームの縁、黒い文字盤、アンバーの目盛り) の針をシタールにしたもの
import cairocffi as c,math,os,random,io,sys
from PIL import Image,ImageFilter
os.chdir(os.path.dirname(os.path.abspath(__file__))+'/..')
T=math.tau; rad=math.radians
def rr(x,a,b,w,h,r):
    x.new_path()
    for p,q,t in((a+w-r,b+r,-90),(a+w-r,b+h-r,0),(a+r,b+h-r,90),(a+r,b+r,180)):x.arc(p,q,r,rad(t),rad(t+90))
    x.close_path()
def lin(a,b,d,e,*st):
    g=c.LinearGradient(a,b,d,e)
    for o,r,gg,bb,*al in st:g.add_color_stop_rgba(o,r,gg,bb,al[0] if al else 1)
    return g
def radg(a,b,r0,d,e,r1,*st):
    g=c.RadialGradient(a,b,r0,d,e,r1)
    for o,r,gg,bb,*al in st:g.add_color_stop_rgba(o,r,gg,bb,al[0] if al else 1)
    return g
def pil(s):return Image.frombuffer('RGBA',(s.get_width(),s.get_height()),bytes(s.get_data()),'raw','BGRa',0,1).copy()
def layer(n):s=c.ImageSurface(c.FORMAT_ARGB32,n,n);x=c.Context(s);x.scale(n/1024,n/1024);return s,x
AMB=(1,.66,.16)
def gourd(x,cx,cy,r,neck):   # 瓜の形の胴
    x.new_path();x.move_to(cx-neck,cy-r*1.28);x.curve_to(cx-neck-r*.05,cy-r*.98,cx-r,cy-r*.72,cx-r,cy);x.curve_to(cx-r,cy+r*.58,cx-r*.55,cy+r*.92,cx,cy+r*.92);x.curve_to(cx+r*.55,cy+r*.92,cx+r,cy+r*.58,cx+r,cy);x.curve_to(cx+r,cy-r*.72,cx+neck+r*.05,cy-r*.98,cx+neck,cy-r*1.28);x.close_path()
def peg(x,px,py,d,s):   # 糸巻き (クンティ)
    x.save();x.translate(px,py);x.scale(d*s,s);x.rotate(rad(-8));x.rectangle(0,-5,26,10);x.set_source_rgb(.55,.30,.08);x.fill()
    for k in range(3):x.arc(32+k*9,0,15-k*2.2,0,T);x.set_source(radg(28+k*9,-6,1,32+k*9,0,16,(0,1,.90,.66),(.5,.86,.50,.14),(1,.38,.16,.03)));x.fill()
    x.arc(57,0,6,0,T);x.set_source_rgb(.98,.94,.84);x.fill();x.restore()
def sitar(x,small,glow=False):   # 原点 = 胴の中心、上向き。大小 2 つの胴、糸巻き、弓なりのフレット、象牙の縁
    w=64 if small else 56; top=-560; R=150
    def neck():
        x.new_path();x.move_to(-w/2,-R);x.line_to(-w/2,top+26);x.curve_to(-w/2,top-4,-14,top-18,0,top-20);x.curve_to(14,top-18,w/2,top-4,w/2,top+26);x.line_to(w/2,-R);x.close_path()
    def main():gourd(x,0,14,R,w/2+2)
    wood=((0,1,.80,.42),(.4,.93,.52,.13),(.8,.60,.24,.04),(1,.36,.12,.02))
    if glow:
        for f in(neck,main):f();x.set_source_rgba(*AMB,1);x.fill()
        return
    if not small:   # 上の小さな胴 (トゥンバ) は棹の裏に見える
        gourd(x,0,top+150,80,20);x.set_source(radg(-26,top+120,4,0,top+150,92,*wood));x.fill_preserve();x.set_line_width(4);x.set_source_rgba(.12,.04,0,.8);x.stroke()
        for i,y in enumerate((top+34,top+82,top+232,top+292)):peg(x,w/2-2,y,1,1.0)
        for y in(top+56,top+104):peg(x,-w/2+2,y,-1,1.0)
    main();x.set_source(radg(-46,-30,8,0,14,R*1.1,*wood));x.fill()
    if not small:   # 表板の縁: 象牙と黒の飾り
        gourd(x,0,16,R-15,w/2-6);x.set_line_width(9);x.set_source_rgb(.98,.93,.80);x.stroke_preserve();x.set_dash([7,11]);x.set_line_width(9);x.set_source_rgb(.20,.08,.03);x.stroke();x.set_dash([])
        for d in(-1,1):   # 葉の彫刻
            x.save();x.translate(0,-88);x.scale(d,1);x.new_path();x.move_to(6,-34);x.curve_to(46,-40,70,-8,64,34);x.curve_to(46,14,20,8,6,10);x.close_path();x.set_source_rgba(.28,.10,.02,.75);x.fill();x.move_to(12,-22);x.curve_to(36,-18,50,0,58,22);x.set_line_width(3);x.set_source_rgba(1,.80,.42,.9);x.stroke();x.restore()
    neck();x.set_source(lin(-w/2,0,w/2,0,(0,.30,.11,.03),(.3,.56,.24,.08),(1,.22,.07,.02)));x.fill()
    if not small:
        for d in(-1,1):x.move_to(d*(w/2-3),-R+4);x.line_to(d*(w/2-3),top+30);x.set_line_width(5);x.set_source_rgb(.98,.92,.78);x.stroke()
    else:neck();x.set_source(lin(-w/2,0,w/2,0,(0,1,.72,.28),(.5,1,.88,.52),(1,.80,.44,.10)));x.fill()
    if not small:   # 弓なりの真鍮フレット
        for i in range(11):
            y=top+66+i*(36.5-i*.55);e=w/2+9
            for wd,cc in((13,(.25,.10,.01)),(8.5,(.93,.66,.20)),(3,(1,.94,.68))):x.move_to(-e,y+9);x.curve_to(-14,y-10,14,y-10,e,y+9);x.set_line_cap(c.LINE_CAP_ROUND);x.set_line_width(wd);x.set_source_rgb(*cc);x.stroke()
        x.set_line_cap(c.LINE_CAP_BUTT);x.set_line_width(3);x.set_source_rgba(1,.98,.90,.95)
        for k in(-13,-4.5,4.5,13):x.move_to(k*.8,top+20);x.line_to(k*1.5,70);x.stroke()
    x.set_source_rgb(*((.16,.06,.01) if small else (.99,.95,.85)));rr(x,-50,62,100,24 if small else 17,6);x.fill()
def draw(n):
    small=n<=64; m=2 if n<512 else 1; N=max(n*m,256); s,x=layer(N)
    # 本体: 黒いアルマイトの板
    rr(x,16,16,992,992,212);x.set_source(lin(0,16,0,1008,(0,.46,.22,.13),(.06,.34,.145,.08),(.5,.23,.085,.045),(1,.11,.035,.02)));x.fill()
    if not small:
        x.save();rr(x,16,16,992,992,212);x.clip();r=random.Random(5)   # 紫檀の木目
        for i in range(150):
            y=r.uniform(-60,1080);A=r.uniform(6,26);q=r.uniform(0,6);x.set_line_width(r.uniform(1,6));x.set_source_rgba(*((.05,.01,0) if r.random()<.68 else (.80,.42,.24)),r.uniform(.05,.26));x.move_to(0,y)
            for k in range(1,33):x.line_to(k*32,y+A*math.sin(q+k*.19)+A*.4*math.sin(q*2+k*.43))
            x.stroke()
        x.restore()
        rr(x,20,20,984,984,208);x.set_line_width(7);x.set_source(lin(0,16,0,1008,(0,.78,.81,.84,.9),(.25,.4,.42,.45,.35),(1,0,0,0,.6)));x.stroke()
        rr(x,46,46,932,932,182);x.set_line_width(13);x.set_source_rgb(.97,.91,.77);x.stroke_preserve();x.set_dash([15,24]);x.set_source_rgb(.20,.07,.03);x.set_line_width(7);x.stroke();x.set_dash([])   # 象牙の縁飾り
    C=512;R=452 if small else 416
    x.arc(C,C+16,R+6,0,T);x.set_source(radg(C,C+16,R-30,C,C+16,R+40,(0,0,0,0,.8),(.6,0,0,0,.6),(1,0,0,0,0)));x.fill()
    # クロームの縁
    x.arc(C,C,R,0,T);x.set_source(lin(C-R*.6,C-R,C+R*.5,C+R,(0,1,1,1),(.22,.66,.69,.72),(.42,.96,.97,.98),(.55,.30,.32,.35),(.74,.62,.65,.68),(.9,.95,.96,.97),(1,.45,.47,.5)));x.fill()
    x.arc(C,C,R-30,0,T);x.set_source(lin(C,C-R,C,C+R,(0,.12,.13,.14),(.5,.45,.47,.5),(1,.95,.96,.97)));x.fill()
    F=R-46;x.arc(C,C,F,0,T);x.set_source(radg(C,C+150,20,C,C,F,(0,.165,.105,.04),(.55,.07,.055,.04),(1,.018,.02,.022)));x.fill()
    # 目盛り
    def scale(al,wd):
        a0,a1=-212,32
        x.set_line_cap(c.LINE_CAP_BUTT);k=8 if small else 24
        for i in range(k+1):
            t=rad(a0+(a1-a0)*i/k);big=small or i%4==0;hot=i>=k*5/6;x.set_source_rgba(*((1,.25,.12) if hot else AMB),al);x.set_line_width((34 if small else 20 if big else 9)+wd);q=F-34;l=(84 if small else 74 if big else 42);x.move_to(C+math.cos(t)*q,C+math.sin(t)*q);x.line_to(C+math.cos(t)*(q-l),C+math.sin(t)*(q-l));x.stroke()
    g,y=layer(N);x0=x;x=y;scale(1,0);x.save();x.translate(C-98,C+142);x.rotate(rad(38));x.scale(.80,.80);sitar(x,small,True);x.restore();x=x0
    im=pil(s);gl=pil(g);blur=gl.filter(ImageFilter.GaussianBlur(N*.022));blur.putalpha(blur.getchannel('A').point(lambda v:int(v*.55)))
    mask,mx=layer(N);mx.arc(C,C,F,0,T);mx.fill();mk=pil(mask).getchannel('A')
    from PIL import ImageChops;blur.putalpha(ImageChops.multiply(blur.getchannel('A'),mk));im.alpha_composite(blur)
    s2,x=layer(N);scale(1,0)
    x.save();x.translate(C-98,C+142);x.rotate(rad(38));x.scale(.80,.80);sitar(x,small);x.restore()
    if not small:   # ガラスの映り込み
        x.save();x.arc(C,C,F,0,T);x.clip();x.new_path();x.arc(C-60,C-470,560,0,T);x.set_source(lin(0,C-F,0,C+60,(0,1,1,1,.26),(1,1,1,1,.02)));x.fill();x.restore()
        x.arc(C,C,F-2,0,T);x.set_line_width(6);x.set_source_rgba(0,0,0,.7);x.stroke()
    im.alpha_composite(pil(s2));return im.resize((n,n),Image.LANCZOS) if N!=n else im
if __name__=='__main__':
    big=draw(1024);big.resize((512,512),Image.LANCZOS).save('assets/icon.png');big.save('/tmp/icon1024.png')
    for d,n in(('mdpi',48),('hdpi',72),('xhdpi',96),('xxhdpi',144),('xxxhdpi',192)):os.makedirs(f'android/res/mipmap-{d}',exist_ok=True);draw(n).save(f'android/res/mipmap-{d}/icon.png')
    L=[draw(n) for n in(16,24,32,48,64,128,256)];L[-1].save('platform/app.ico',format='ICO',sizes=[i.size for i in L],append_images=L[:-1])
    # Mac は 824/1024 の大きさで余白を取る決まり
    M=lambda n:(lambda b:(b.paste(draw(round(n*.84)) if n<256 else big.resize((round(n*.84),)*2,Image.LANCZOS),((n-round(n*.84))//2,)*2),b)[1])(Image.new('RGBA',(n,n)))
    Q=[M(n) for n in(16,32,64,128,256,512,1024)];Q[-1].save('apple/Sitar.icns',append_images=Q[:-1])
    sh=Image.new('RGB',(1500,620),(232,232,232));sh.paste((38,42,48),(900,0,1500,620));sh.paste(big.resize((560,560),Image.LANCZOS),(20,30),big.resize((560,560),Image.LANCZOS));X=620
    for n in(192,48,32,16):
        for ox in(0,300):i=draw(n);sh.paste(i,(X+ox,{192:40,48:270,32:360,16:430}[n]),i)
    sh.save('/tmp/icons.png')
