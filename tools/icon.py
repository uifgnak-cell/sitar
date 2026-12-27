import cairocffi as c,math,sys
from PIL import Image
def draw(n,out,pad=0):
    s=c.ImageSurface(c.FORMAT_ARGB32,n,n);x=c.Context(s);x.scale(n/512,n/512)
    x.new_path();r=96
    for a,b,t in((416,96,-90),(416,416,0),(96,416,90),(96,96,180)):x.arc(a,b,r,math.radians(t),math.radians(t+90))
    x.close_path();x.set_source_rgb(.063,.157,.165);x.fill()
    x.translate(256,256);x.rotate(math.radians(38));x.translate(-256,-256)
    g=c.LinearGradient(218,0,294,0);g.add_color_stop_rgb(0,.24,.08,.05);g.add_color_stop_rgb(.4,.52,.25,.15);g.add_color_stop_rgb(1,.24,.08,.05)
    x.set_source(g);x.rectangle(222,28,68,300);x.fill()
    g=c.RadialGradient(236,350,10,256,376,112);g.add_color_stop_rgb(0,.66,.34,.2);g.add_color_stop_rgb(1,.3,.1,.06);x.set_source(g);x.arc(256,376,100,0,7);x.fill()
    x.set_source_rgb(.87,.71,.38);x.set_line_width(7)
    for i in range(9):
        y=52+i*(34-i*1.1);x.move_to(218,y);x.curve_to(236,y-9,276,y-9,294,y);x.stroke()
    x.set_source_rgb(.96,.92,.83);x.rectangle(224,392,64,14);x.fill()
    x.set_line_width(4)
    for k in(236,249,262,275):x.move_to(k,34);x.line_to(k,398);x.stroke()
    s.write_to_png(out)
draw(256,'assets/icon.png')
for d,n in(('mdpi',48),('hdpi',72),('xhdpi',96),('xxhdpi',144),('xxxhdpi',192)):
    import os;os.makedirs(f'android/res/mipmap-{d}',exist_ok=True);draw(n,f'android/res/mipmap-{d}/icon.png')
Image.open('assets/icon.png').save('platform/app.ico',sizes=[(16,16),(32,32),(48,48),(256,256)])
