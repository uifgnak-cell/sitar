# ロゴ「s;tar」。葦ペン(カラム)を一定の角度で動かした軌跡から字形を作り、1文字のフォントにする
import numpy as np,math,sys
from shapely.geometry import Polygon,MultiPoint
from shapely.ops import unary_union
from shapely import affinity
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
def spline(p,n=60):
    p=np.array(p,float);q=np.vstack([2*p[0]-p[1],p,2*p[-1]-p[-2]]);o=[]
    for i in range(1,len(q)-2):
        a,b,c,d=q[i-1:i+3]
        for t in np.linspace(0,1,n,endpoint=False):o.append(.5*(2*b+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3))
    return np.array(o+[p[-1]])
def pen(p,w=92,ang=62,w0=1,w1=1,thin=15):
    """w0,w1: 入りと抜きの細さ"""
    w*=1.12;c=spline(p);n=len(c);out=[];a=math.radians(ang);u=np.array([math.cos(a),math.sin(a)]);v=np.array([-u[1],u[0]])
    def nib(i):
        t=i/(n-1);k=w*min(1,w0+(1-w0)*min(1,t/.3))*min(1,w1+(1-w1)*min(1,(1-t)/.35));return [c[i]+u*k/2*s+v*thin/2*r for s,r in((1,1),(1,-1),(-1,-1),(-1,1))]
    for i in range(n-1):out.append(MultiPoint(nib(i)+nib(i+1)).convex_hull)
    return unary_union(out)
def dot(x,y,s=58,r=8):return affinity.rotate(Polygon([(x-s,y),(x,y+s*.92),(x+s,y),(x,y-s*.92)]),r,origin=(x,y))
G=[
 # s: ى の大きな腹を持つ形
 pen([(395,395),(345,452),(262,440),(222,375),(268,305),(352,240),(372,140),(300,28),(165,-22),(45,20),(8,130),(40,215)],96,60,.55,.12),
 # ; : ひし形の点と و の尾
 dot(545,330,62),pen([(520,112),(575,118),(600,60),(560,-40),(455,-120)],84,55,.8,.08),
 # t: アリフの縦線から基線へ
 pen([(742,690),(772,640),(768,420),(766,200),(800,55),(900,18),(1010,24)],92,48,.35,1),
 pen([(640,398),(720,430),(810,412),(905,452)],74,66,.3,.2),
 # a: 輪 + 縦線、基線でつながる
 pen([(1010,24),(1090,30),(1200,70),(1262,190),(1215,318),(1105,330),(1035,225),(1060,95),(1160,30),(1290,24),(1400,24)],86,58,1,1),
 pen([(1270,372),(1282,250),(1290,110),(1350,28),(1430,24)],80,48,.6,1),
 # r: 立ち上がって右へ長く払う
 pen([(1400,24),(1475,40),(1522,130),(1530,300),(1520,372)],84,50,1,.6),
 pen([(1522,250),(1580,345),(1675,392),(1765,345),(1800,270)],96,60,.5,.22),
]
U=unary_union(G).buffer(11).buffer(-17).buffer(6)
U=unary_union([Polygon(g.exterior,[r for r in g.interiors if Polygon(r).area>4000]) for g in getattr(U,'geoms',[U])]).simplify(.5)
x0,y0,x1,y1=U.bounds;U=affinity.translate(U,-x0,0)
p=TTGlyphPen(None)
for g in getattr(U,'geoms',[U]):
    for ring,cw in[(g.exterior,True)]+[(r,False) for r in g.interiors]:
        c=list(ring.coords)[:-1]
        if ring.is_ccw==cw:c=c[::-1]
        p.moveTo(tuple(map(round,c[0])));[p.lineTo(tuple(map(round,q))) for q in c[1:]];p.closePath()
W=round(x1-x0);f=FontBuilder(1000,isTTF=True);f.setupGlyphOrder(['.notdef','logo']);f.setupCharacterMap({0xE000:'logo'});f.setupGlyf({'.notdef':TTGlyphPen(None).glyph(),'logo':p.glyph()})
f.setupHorizontalMetrics({'.notdef':(500,0),'logo':(W,0)});f.setupHorizontalHeader(ascent=800,descent=-250);f.setupNameTable({'familyName':'Sitar Logo','styleName':'Regular'});f.setupOS2();f.setupPost();f.save(sys.argv[1]);print(W,y0,y1)
