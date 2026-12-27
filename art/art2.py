'''Sprite thần thú 96x96 theo dáng + tham số; hào quang Thần Hóa 128x128.'''
import math, random, numpy as np
from PIL import Image
from pxl import *
import pxl, gen_sprites as G, gen_legends as L
S=96
EYE_MODE='open'
E=lambda x,y,a,b,r=0:ell(x,y,a,b,r,S,S)
Q=lambda pts:poly(pts,S,S)
C=lambda a,b,u,v:cap(a,b,u,v,S,S)
def H(s): return hexc('#'+s)
# base,light,dark,line,belly,accent,accent_light,eye
PAL={k:[H(x) for x in v.split()] for k,v in dict(
 chutuoc='d91e36 ff5a3c 8c0f2e 33040f ffd27a ffb400 fff2a8 ffef5a',
 xichlong='c9301c f2662f 85160f 2e0704 ffcf7a ffb627 ffe98a ffe14a',
 hoasu='e88a26 ffb84a ab5a12 3a1a04 ffe6b0 e2361f ff8a2a ff3a1a',
 huyenvu='23415e 3d6b8c 142a42 050f1c 9fc8d8 39e0ff c8f8ff ff4a5a',
 conbang='2a4fb0 4d7fe0 172f75 060f30 cfe8ff 7ff5ff e6ffff ffd83a',
 bachxa='e8f0fa ffffff a9bcd8 22304e cfe4ff 5ac8ff d6f6ff ff3a6a',
 locthan='f4e3b0 fffbe0 c9a862 3f2a0c ffffff ff5fa8 ffd23a 8a4aff',
 thanhloan='0fae8e 3fe0b4 08745f 022e26 d8ffe8 b6ef4a f4ffb0 ffd83a',
 moclong='4f8a34 7cb84a 2f5a1f 112607 e8dc9a c98a3a ffe08a ff9a1a',
 loilong='4a2fa8 7656e0 2a176a 0d0530 d8ccff ffe53a fffcc0 5affff',
 loidieu='f0b818 ffe04a a9740a 362000 fff3c0 45d8ff e0fbff 2a8cff',
 loilang='565c86 8189b8 333756 0c0e22 d8dcf4 5ff0ff e8ffff ffe83a',
 voi9nga='9a8f86 c2b8ae 6b615a 231d19 ded4c8 ffc22e fff0a0 ff9a1a',
 nghe='c87a3c eaa862 8c4f20 331705 f6dcae 2fc9a0 b4fce4 ffdf2a',
 dialong='9c6a34 c8934e 664119 251303 e8cc90 ff8a1a ffd25a 4affb0',
 phonglong='38b8b0 7ee8d8 1c7a80 04282e f0fffc c8b8ff f2ecff ffd83a',
 daibang='7a4a22 ab7236 4c2a10 1a0c02 f6ead0 ffc61a fff29a ff3a1a',
 cuuvi='dff8f2 ffffff 96cfc8 123c40 ffffff 36d8c0 b0fff0 b23aff').items()}
def make(k):
    base,lt,dk,ln,bel,ac,acl,eyec=PAL[k]
    c=Canvas(S,S); M=lambda x,s:48+s*x
    def P(m,col=base,l=lt,d=dk,tex=None,band=2): return part(c,m,col,l,d,ln,band,tex)
    def F(pts,col): return part(c,Q(pts),col,None,None,ln)
    def horn(x0,y0,x1,y1,w=4):
        for s in (-1,1): part(c,C((M(x0,s),y0),(M(x1,s),y1),w,1),ac,acl,None,ln,1)
    def antler(y,L_,n):
        for s in (-1,1):
            part(c,C((M(7,s),y),(M(15,s),y-L_),4,2),ac,acl,None,ln,1)
            for i in range(1,n+1):
                t=i/(n+1); x=7+8*t; yy=y-L_*t
                part(c,C((M(x,s),yy),(M(x+10,s),yy-5),3,1),ac,acl,None,ln,1)
    def eyes(y,dx):
        for s in (-1,1):
            x=M(dx,s)
            if EYE_MODE in ('blink','sleep','happy'):
                for i in range(-5,6):
                    yy=y+(abs(i)//2-1 if EYE_MODE=='happy' else (0 if EYE_MODE=='blink' else 2-abs(i)//2))
                    c.px(x+i,yy,ln); c.px(x+i,yy+1,ln)
                continue
            part(c,Q([(x-s*5,y-2),(x,y),(x+s*5,y-4),(x+s*3,y+2),(x-s*2,y+3)]),eyec,None,None,ln)
            c.fill(E(x,y+.5,1,2),ln); c.px(x-1,y-1,G.WHITE)
            for i in range(-6,8): c.px(x+s*i,y-4-max(0,i)//2,ln); c.px(x+s*i,y-5-max(0,i)//2,ln)
    def scales(c_,m):
        for y,x in zip(*np.nonzero(m)):
            r=y//4
            if y%4==3 and (x+r*3)%6<4 or (x+r*3)%6==0 and y%4==2: c_.a[y,x]=dk
    def legs(spread=14):
        for s in (-1,1):
            P(C((M(spread,s),66),(M(spread+2,s),84),12,10)); P(E(M(spread+3,s),87,8,5))
            for o in (-4,0,4): part(c,Q([(M(spread+3,s)+o-1,89),(M(spread+3,s)+o,94),(M(spread+3,s)+o+1,89)]),acl,None,None,ln)
    def head(hy,rx=17,ry=15,muzzle=True):
        P(E(48,hy,rx,ry))
        if muzzle: part(c,E(48,hy+9,10,7),bel,None,None,ln,1); c.fill(E(48,hy+5,3,2),ln)
        c.pxs([(48+o,hy+11+abs(o)//4) for o in range(-6,7)],ln)
        for s in (-1,1): F([(M(5,s),hy+11),(M(4,s),hy+17),(M(2,s),hy+12)],G.WHITE)
    def gem(y,r=4): part(c,Q([(48,y-r-2),(48-r+1,y),(48,y+r),(48+r-1,y)]),acl,None,None,ln)
    def flames(pts):
        for x,y,h in pts:
            F([(x-6,y),(x-4,y-h*.5),(x-6,y-h*.8),(x-1,y-h*.55),(x+1,y-h),(x+3,y-h*.5),(x+7,y-h*.7),(x+6,y)],ac)
            c.fill(Q([(x-3,y),(x,y-h*.6),(x+3,y)]),acl)

    if k in ('hoasu','loilang','nghe','locthan','cuuvi'):
        if k=='cuuvi':
            for a in (-85,-64,-43,-22,0,22,43,64,85):
                x=48+44*math.sin(math.radians(a)); y=62-48*math.cos(math.radians(a))
                P(C((48,68),((48+x)/2,(62+y)/2),8,14)); P(C(((48+x)/2,(62+y)/2),(x,y),14,2)); c.fill(E(x,y+2,2,4,a),ac)
        elif k=='locthan':
            for i,col in enumerate(['ff4a5a','ff9a2a','ffe23a','6adf4a','3ad8ff','4a6aff','9a4aff','ff5fd0','ffffff']):
                a=-92+i*23; x=48+42*math.sin(math.radians(a)); y=58-40*math.cos(math.radians(a))
                part(c,C((48,62),(x,y),3,9),H(col),None,None,ln,1)
        else:
            P(C((64,78),(82,64),9,7)); P(C((82,64),(80,44),7,5)); flames([(80,48,22)])
        if k=='hoasu':
            flames([(48+32*math.sin(a),42-26*math.cos(a)+10,20) for a in [-1.7,-1.15,-.6,0,.6,1.15,1.7]])
        if k in ('nghe','loilang'):
            for s in (-1,1):
                for x,y in [(36,30),(34,44),(28,56)]: F([(M(10,s),y-4),(M(x,s),y-14),(M(x-9,s),y-4),(M(x-3,s),y-2),(M(12,s),y+10)],ac)
        P(E(48,65,19,19)); part(c,E(48,69,11,14),bel,None,None,ln,1)
        for y in range(62,82,5): c.pxs([(x,y+abs(x-48)//5) for x in range(40,57)],dk)
        legs()
        for s in (-1,1): P(Q([(M(10,s),30),(M(23,s),10),(M(22,s),36)])); F([(M(13,s),28),(M(20,s),16),(M(19,s),31)],ac)
        if k=='locthan': antler(30,24,3)
        if k=='nghe': antler(30,14,1)
        head(42)
        if k=='loilang':
            for s in (-1,1): F([(M(14,s),46),(M(27,s),50),(M(18,s),52),(M(23,s),60),(M(8,s),55)],bel)
            F([(52,20),(43,33),(48,33),(44,42),(56,29),(50,29)],ac)
        eyes(40,8); gem(31)
    elif k in ('chutuoc','thanhloan','loidieu','daibang'):
        if k!='daibang':
            for i,(x,y) in enumerate([(14,90),(30,94),(5,72)]):
                for s in (-1,1):
                    part(c,C((M(4,s),66),(M(48-x,s),y-2),6,3),base,lt,None,ln,1)
                    F([(M(48-x-6,s),y-2),(M(48-x,s),y-9),(M(48-x+4,s),y-1),(M(48-x,s),y+3)],ac); c.fill(E(M(48-x,s),y-2,2,2),acl)
        tips={'chutuoc':[(46,4),(47,18),(47,32),(43,45),(37,56)],'thanhloan':[(42,6),(47,22),(46,40),(40,52),(32,62)],
              'loidieu':[(47,8),(36,18),(47,28),(34,38),(45,50)],'daibang':[(47,14),(47,26),(46,39),(44,51),(38,62)]}[k]
        for s in (-1,1):
            for i,(x,y) in enumerate(tips):
                F([(M(9,s),40+i*4),(M(x-18,s),y+6+i),(M(x,s),y),(M(x-7,s),y+13),(M(12,s),58+i)],[dk,base,base,ac,acl][i])
            P(C((M(10,s),46),(M(31,s),25),11,6))
        P(E(48,60,15,20)); part(c,E(48,65,9,14),bel,None,None,ln,1)
        for y in range(58,78,5): c.pxs([(x,y+2-abs((x%6)-3)) for x in range(41,56)],ac)
        for s in (-1,1):
            part(c,C((M(7,s),76),(M(9,s),88),5,4),ac,acl,None,ln,1)
            for o in (-5,0,5): part(c,C((M(9,s),87),(M(9,s)+o,93),3,1),acl,None,None,ln,1)
        for o,h in [(0,24),(-9,18),(9,18),(-15,9),(15,9)]:
            F([(48+o*.3-4,22),(48+o,28-h),(48+o*.3+4,22)],ac if o%2 else acl)
        P(E(48,30,14,13)); eyes(28,7)
        P(Q([(41,33),(55,33),(52,41),(48,47),(48,39)]),ac,acl,None,band=1); gem(20,3)
    elif k in ('xichlong','bachxa','moclong','loilong','dialong','phonglong'):
        coil=[(58,82),(82,84),(88,62),(72,46),(84,26),(72,8)]
        left=[(38,82),(14,86),(6,66),(20,52),(8,34),(16,18)]
        for pts in (coil,left):
            if k=='bachxa' and pts is left: continue
            for i in range(5):
                P(C(pts[i],pts[i+1],17-i*2.6,14.4-i*2.6),tex=scales)
                if k!='bachxa': F([(pts[i][0]-3,pts[i][1]-6),(pts[i][0],pts[i][1]-15+i),(pts[i][0]+4,pts[i][1]-5)],ac)
            x,y=pts[-1]
            if k!='bachxa': flames([(x,y+4,16)])
        P(C((48,86),(48,52),32,20),tex=scales); part(c,C((48,86),(48,55),17,11),bel,None,None,ln,1)
        for y in range(56,92,5): c.pxs([(x,y) for x in range(40,57)],dk)
        P(E(48,86,27,9),tex=scales); part(c,E(48,88,13,5),bel,None,None,ln,1)
        if k=='bachxa':
            for s in (-1,1): P(Q([(M(8,s),20),(M(36,s),30),(M(34,s),48),(M(8,s),66)])); F([(M(18,s),32),(M(29,s),38),(M(19,s),50)],acl)
        else:
            for s in (-1,1):
                P(C((M(13,s),60),(M(26,s),70),9,7))
                for o in (-5,0,5): part(c,C((M(26,s),70),(M(29,s)+o*s,80-abs(o)),3,1),acl,None,None,ln,1)
                for x,y in [(33,18),(36,32),(30,46)]: F([(M(10,s),24),(M(x,s),y),(M(x-10,s),y+4),(M(x-5,s),y+10),(M(9,s),44)],ac)
        if k=='moclong':
            antler(22,19,3)
            for s in (-1,1):
                for x,y in [(17,6),(27,12),(10,8)]: part(c,E(M(x,s),y,6,3,s*-30),H('8fe04a'),H('d0ff8a'),None,ln,1)
        elif k=='loilong': antler(22,18,2); horn(3,20,6,1,5)
        elif k=='dialong': horn(10,24,32,8,9); horn(5,19,12,2,6)
        elif k!='bachxa': antler(22,18,2)
        head(32,16,14,muzzle=False); part(c,E(48,41,13,8),bel,None,dk,ln,1)
        for s in (-1,1):
            c.fill(E(M(5,s),38,1.6,1.6),ln)
            if k!='bachxa': part(c,C((M(10,s),42),(M(26,s),52),2.6,1),acl,None,None,ln,1); part(c,C((M(26,s),52),(M(33,s),43),1.6,1),acl,None,None,ln,1)
            F([(M(7,s),45),(M(5,s),53),(M(3,s),46)],G.WHITE)
        c.pxs([(x,45) for x in range(39,58)],ln); eyes(29,8); gem(21,5)
    elif k=='huyenvu':
        def hx(c_,m):
            for y,x in zip(*np.nonzero(m)):
                if y%9==0 or (x+(y//9%2)*6)%12==0: c_.a[y,x]=ac
        P(E(48,58,39,28),tex=hx)
        for a in range(165,376,30):
            x=48+39*math.cos(math.radians(a)); y=58+28*math.sin(math.radians(a))
            F([(x-5,y+2),(48+(x-48)*1.25,58+(y-58)*1.4),(x+5,y-2)],acl)
        pts=[(74,66),(88,50),(80,30),(62,24),(66,10),(50,9)]
        for i in range(5): P(C(pts[i],pts[i+1],12,11),H('1f8a72'),H('46c8a4'),H('0f5446'),tex=None)
        P(E(46,10,11,8),H('1f8a72'),H('46c8a4'),H('0f5446'))
        for s in (-1,1): part(c,E(46+s*5,8,2,2),eyec,None,None,ln)
        F([(45,17),(44,23),(46,19),(48,23),(47,17)],H('ff4a6a'))
        legs(28); part(c,E(48,77,34,8),dk,base,None,ln,1)
        head(58,16,15); eyes(55,8); gem(46)
    elif k=='conbang':
        for s in (-1,1):
            for i,(x,y) in enumerate([(47,16),(46,32),(42,46),(36,58)]):
                F([(M(18,s),50+i*3),(M(x-14,s),y+10),(M(x,s),y),(M(x-5,s),y+14),(M(20,s),68+i*2)],[dk,base,ac,acl][i])
        for s in (-1,1): P(Q([(48,80),(M(30,s),96),(M(22,s),82),(48,70)]))
        P(E(48,54,29,29)); part(c,E(48,68,22,15),bel,None,None,ln,1)
        for x in range(32,66,6): c.pxs([(x+(y-68)*(x-48)//40,y) for y in range(66,82)],dk)
        for o,h in [(0,22),(-10,15),(10,15)]: F([(48+o*.6,26),(48+o*1.7,26-h),(48+o*.6+2,16),(48+o*.6+4,28)],acl)
        F([(44,32),(48,2),(52,32)],H('ffd257')); eyes(48,14); gem(38,5)
        c.pxs([(x,62-((x-48)**2)//90) for x in range(28,69)],ln); c.pxs([(x,63-((x-48)**2)//90) for x in range(28,69)],ln)
    elif k=='voi9nga':
        P(E(48,66,28,22)); legs(20)
        part(c,E(48,72,17,10),ac,acl,None,ln,1)
        for s in (-1,1):
            P(E(M(27,s),42,17,23,s*-18)); part(c,E(M(28,s),43,10,16,s*-18),H('d8a0a0'),None,None,ln,1)
        head(36,19,19,muzzle=False)
        ivory,il=H('fff4d8'),G.WHITE
        for s in (-1,1):
            for x,y,ex,ey in [(13,46,38,68),(11,49,30,80),(9,52,20,86),(7,54,12,74)]:
                part(c,C((M(x,s),y),(M(ex-4,s),ey),5,4),ivory,il,None,ln,1); part(c,C((M(ex-4,s),ey),(M(ex+4,s),ey-7),4,1),ivory,il,None,ln,1)
        P(C((48,46),(48,66),13,10)); P(C((48,66),(48,82),10,8)); P(C((48,82),(58,86),8,5))
        part(c,C((48,44),(48,73),3,1),ivory,il,None,ln,1)
        for y in range(52,80,5): c.pxs([(x,y) for x in range(44,53)],dk)
        eyes(36,11)
        F([(30,24),(34,9),(41,17),(48,3),(55,17),(62,9),(66,24)],ac); gem(19,5)
    return c.image()

ELC={'fire':('ff6a1a','ffe27a'),'water':('2ab0ff','c8f6ff'),'wood':('4ee060','e4ff9a'),'electric':('ffd21a','fffde0'),'earth':('d89a3a','ffe6a8'),'wind':('46e0d0','e8fffc')}
def aura(sprite,el,tier,N=128,t=0):
    '''tier 1=hiếm (viền sáng, linh châu), 2=cực hiếm (+trận pháp, vòng sáng), 3=Thần Hóa (+cánh năng lượng).'''
    c1,c2=[H(x) for x in ELC[el]]
    out=Image.new('RGBA',(N,N),(0,0,0,0)); ox=(N-sprite.width)//2; oy=max(0,N-sprite.height-4); k=N/128
    def put(m,col,a):
        lay=np.zeros((N,N,4),np.uint8); lay[m]=(*col[:3],a); out.alpha_composite(Image.fromarray(lay))
    e=lambda x,y,a,b,r=0:ell(x*k,y*k,a*k,b*k,r,N,N); q=lambda p:poly([(x*k,y*k) for x,y in p],N,N)
    h=64; gy=118
    if tier>=2:
        put(e(h,gy,58,9)&~e(h,gy,54,7),c1,230); put(e(h,gy,44,6)&~e(h,gy,42,5),c2,220)
        for i in range(12):
            a=i/12*6.283+t; put(e(h+50*math.cos(a),gy+7*math.sin(a),2,2),c2,255)
        cy=oy/k+sprite.height/k*.36; R=44
        put(e(h,cy,R,R)&~e(h,cy,R-3,R-3),c1,200)
        for i in range(12):
            a=i/12*6.283; x,y=math.cos(a),math.sin(a)
            put(q([(h+x*R-y*3,cy+y*R+x*3),(h+x*(R+10),cy+y*(R+10)),(h+x*R+y*3,cy+y*R-x*3)]),c2,220)
    if tier>=3:
        for s in (-1,1):
            for i,(dx,dy) in enumerate([(62,10),(63,30),(60,50),(52,68),(42,82)]):
                put(q([(h+s*14,64+i*5),(h+s*dx,dy),(h+s*(dx-12),dy+14),(h+s*16,79+i*5)]),c1 if i%2==0 else c2,210)
    m=np.zeros((N,N),bool); a=np.array(sprite)[...,3]>0; m[oy:oy+a.shape[0],ox:ox+a.shape[1]]=a
    d=m
    for i,al in enumerate([200,130,80,40][:2+min(tier,2)]):
        nd=dilate(d); put(nd&~d,c2 if i==0 else c1,al); d=nd
    out.alpha_composite(sprite,(ox,oy))
    rnd=random.Random(7)
    for i in range([8,18,30][tier-1]):
        x=rnd.randrange(3,125); y=(rnd.randrange(3,116)-int(t*20))%116+3
        put(e(x,y,1,3) if i%3==0 else e(x,y,1.5,1.5),c2 if i%2 else c1,240)
    return out
