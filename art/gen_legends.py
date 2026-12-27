'''6 loài thần thú mới (mỗi hệ 1 loài, 3 giai đoạn), dùng chung pxl.py và tư thế của gen_sprites.'''
import math, os, numpy as np
from PIL import Image
from pxl import *
import gen_sprites as G

def PT(c,m,p,col=None,lt=None,dk=None,band=1,tex=None):
    return part(c,m,col or p.base,lt if lt else p.light,dk if dk else p.dark,p.line,band,tex)
def flat(c,m,col,p): return part(c,m,col,None,None,p.line)
def M(x,sx): return 32+sx*x
def horn(c,pts,col,lt,p):
    for a,b,w0,w1 in pts: part(c,cap(a,b,w0,w1),col,lt,None,p.line,1)

G.P.update({
 'phoenix':Pal(base='#e8392b',light='#ff7a3c',dark='#a81d2a',line='#3d0b14',gold='#ffc233',gold_l='#fff0a0',gold_d='#d0801a',hot='#ff8a1f',teal='#35e0d0',belly='#ffd98a',eye='#ffe14a'),
 'dragon':Pal(base='#2463c9',light='#4f9cf0',dark='#173f8f',line='#0a1438',belly='#bfeaff',belly_d='#7fc3ea',gold='#ffd257',gold_l='#fff3b0',mane='#35e6e0',mane_d='#14a5b8',pearl='#e8fbff',eye='#ffd83a'),
 'qilin':Pal(base='#27a06a',light='#62d695',dark='#15704d',line='#08301f',belly='#f3edbe',belly_d='#d3c67f',gold='#ffcb3d',gold_l='#fff09a',gold_d='#c98b14',mane='#b6ef4a',mane_d='#62b52a',hoof='#5a3a1c',eye='#ffb020'),
 'tiger':Pal(base='#eef1fa',light='#ffffff',dark='#b4bcd8',line='#1c1c38',stripe='#2b2d52',gold='#ffd83a',gold_l='#fff6a8',bolt='#62dcff',bolt_w='#e8fdff',nose='#ff8fa8',eye='#35d6ff'),
 'turtle':Pal(base='#e3a81e',light='#ffd95a',dark='#a96f10',line='#3b2504',skin='#8fae5a',skin_l='#b9d27c',skin_d='#62803a',belly='#f7e4a6',gem='#44e6b0',gem_l='#d0fff0',rock='#8a6a48',rock_l='#b4946c',eye='#ff5a2a'),
 'pegasus':Pal(base='#f4fbff',light='#ffffff',dark='#b9d4e8',line='#1f3f5c',mane='#3fd6c6',mane_l='#a6fff0',mane_d='#1f9a9a',wing='#d9f6ff',wing_m='#8fd8f0',wing_d='#4f9ad0',gold='#ffd257',gold_l='#fff3b0',eye='#3a7bff'),
})

def phoenix(s,t):
    p=G.P['phoenix'];c=Canvas();hy=[30,24,22][s]
    if s>=1:  # đuôi lông công
        for sx in (-1,1):
            for ex,ey in ([(17,56)] if s==1 else [(27,50),(19,57),(8,58)]):
                part(c,cap((M(3,sx),45),(M(ex,sx),ey+t),4,2),p.gold,p.gold_l,None,p.line,1)
                flat(c,ell(M(ex,sx),ey+t,3,3),p.hot,p); c.fill(ell(M(ex,sx),ey+t,1.3,1.3),p.teal)
    for sx in (-1,1):  # cánh lửa nhiều lớp
        if s==0:
            for x,y,col in [(23,33,p.gold),(24,41,p.hot),(21,48,p.base)]: flat(c,poly([(M(8,sx),42),(M(x,sx),y-t),(M(x-5,sx),y+8),(M(8,sx),50)]),col,p)
            continue
        tips=[(22,19),(29,17),(30,28),(27,37),(21,44)] if s==1 else [(20,4),(29,7),(31,18),(31,29),(26,39)]
        for i,(x,y) in enumerate(reversed(tips)):
            col=[p.base,p.base,p.hot,p.hot,p.gold][i]
            part(c,poly([(M(7,sx),33+i),(M(x-7,sx),y+5+t),(M(x,sx),y+t),(M(x-3,sx),y+10+t),(M(9,sx),44)]),col,None,None,p.line)
        part(c,cap((M(8,sx),38),(M(19,sx),27+t),7,4),p.base,p.light,p.dark,p.line,1)
    PT(c,ell(32,[47,44,43][s],[11,9,10][s],[10,12,13][s]),p)
    part(c,ell(32,[50,47,46][s],6,[6,8,9][s]),p.belly,None,p.gold,None,1)
    if s>=1:
        for y in (43,48): c.pxs([(29,y),(30,y+1),(31,y),(33,y),(34,y+1),(35,y)],p.gold_d)
    for fx in (27,37): c.pxs([(fx,y) for y in range(54,58)]+[(fx-2,58),(fx-1,57),(fx+1,57),(fx+2,58)],p.gold_d)
    for k,(dx,h) in enumerate([(0,[7,13,16][s])]+([(-6,9),(6,9)] if s>=1 else [])+([(-10,4),(10,4)] if s==2 else [])):
        flat(c,poly([(32+dx*.4-2,hy-7),(32+dx+(t if k%2 else -t),hy-7-h),(32+dx*.4+3,hy-7)]),p.gold if k==0 else p.hot,p)
    PT(c,ell(32,hy,[12,10,10][s],[11,9,9][s]),p)
    if s==2: c.fill(poly([(32,hy-8),(30,hy-5),(32,hy-2),(34,hy-5)]),p.teal)
    part(c,poly([(29,hy+3),(35,hy+3),(32,hy+10)]),p.gold,p.gold_l,p.gold_d,p.line,1)
    return c,dict(ex=5.5,ey=hy-1,my=hy+12,mx=32,nomouth=True)

def dragon(s,t):
    p=G.P['dragon'];c=Canvas();hy=[31,27,25][s]
    def sc(c_,m):
        for y,x in zip(*np.nonzero(m)):
            if y%4==0 and (x+(y//4)*2)%4<2: c_.a[y,x]=p.dark
    # thân rắn cuộn
    pts=[[(44,52),(52,50),(55,43),(50,39)],[(42,52),(54,50),(58,38),(48,30),(52,20)],[(42,52),(55,53),(59,42),(54,33),(58,22),(54,13)]][s]
    n=len(pts)-1
    for i in range(n):
        w0=[9,11,11][s]*(1-i/(n+1)); w1=[9,11,11][s]*(1-(i+1)/(n+1))
        PT(c,cap(pts[i],pts[i+1],w0,w1),p,tex=sc)
    ex,ey=pts[-1]
    for a in (-6,0,6): flat(c,poly([(ex-2,ey+1),(ex+a+(t if a else 0),ey-8+abs(a)*.5),(ex+2,ey+1)]),p.mane,p)
    if s==2:
        L2=[(22,52),(9,53),(5,42),(10,33),(6,23),(10,16)]
        for i in range(5): PT(c,cap(L2[i],L2[i+1],10-i*1.5,8.5-i*1.5),p,tex=sc)
        for a in (-4,0,4): flat(c,poly([(8,17),(10+a,8+abs(a)*.5),(12,17)]),p.mane,p)
    PT(c,ell(32,48,[10,11,12][s],[9,10,10][s]),p,tex=sc)
    part(c,ell(32,49,6,8),p.belly,None,p.belly_d,None,1)
    for y in (45,49,53): c.pxs([(x,y) for x in range(28,37)],p.belly_d)
    for sx in (-1,1):  # chân vuốt
        PT(c,cap((M(9,sx),47),(M(14,sx),54),6,5),p)
        for k in (-2,0,2): c.pxs([(M(14,sx)+k,57),(M(14,sx)+k,58)],p.gold_l)
    if s>=1:  # bờm
        for sx in (-1,1):
            for x,y in [(19,-7),(21,1),(18,9)][:2+(s==2)]:
                flat(c,poly([(M(8,sx),hy-6),(M(x,sx),hy+y+(t if y>0 else 0)),(M(8,sx),hy+6)]),p.mane,p)
    for sx in (-1,1):  # sừng hươu
        L=[6,13,17][s]
        br=[((M(6,sx),hy-7),(M(11,sx),hy-7-L),4,2)]
        if s>=1: br.append(((M(9,sx),hy-7-L*.5),(M(17,sx),hy-9-L*.6),3,1))
        if s==2: br.append(((M(11,sx),hy-6-L),(M(7,sx),hy-13-L),2,1))
        horn(c,br,p.gold,p.gold_l,p)
    PT(c,ell(32,hy,[12,12,12][s],9),p)
    PT(c,ell(32,hy+7,[8,10,10][s],6),p)
    part(c,ell(32,hy+10,7,3),p.belly,None,p.belly_d,None,1)
    for sx in (-1,1):
        c.fill(ell(M(3,sx),hy+5,1.4,1.2),p.line)
        c.pxs([(M(x,sx),y) for x,y in [(8,hy+6),(10,hy+7),(12,hy+7),(14,hy+6),(16,hy+4+t),(17,hy+2+t),(9,hy+6),(11,hy+7),(13,hy+7),(15,hy+5)]][:[4,10,10][s]],p.gold_l)
        if s: c.pxs([(M(4,sx),hy+12),(M(4,sx),hy+13),(M(3,sx),hy+12)],p.pearl)
    if s==2:  # long châu
        part(c,ell(32,52+t,5,5),p.pearl,None,p.mane,p.line,2); c.px(30,50+t,G.WHITE)
        for sx in (-1,1): flat(c,ell(M(6,sx),54,2.5,2.5),p.base,p)
    c.fill(poly([(32,hy-8),(30,hy-5),(32,hy-3),(34,hy-5)]),p.gold)
    return c,dict(ex=6,ey=hy-1,my=hy+10,mx=32,nomouth=True)

def qilin(s,t):
    p=G.P['qilin'];c=Canvas();hy=[30,27,25][s]
    def sc(c_,m):
        for y,x in zip(*np.nonzero(m)):
            if (y%4==0 and (x+y//4*2)%4) or (y%4==3 and (x+y//4*2)%4==0): c_.a[y,x]=p.dark
    for k,(x,y) in enumerate([(56,38),(58,28),(53,21)][:s+1]):  # đuôi lửa lá
        PT(c,cap((42,50),(x-3,y+5),5,4),p); flat(c,poly([(x-6,y+7),(x-4+t,y-4),(x,y+1),(x+5,y-6),(x+4,y+8)]),p.mane if k%2==0 else p.gold,p)
    PT(c,ell(32,46,[11,12,13][s],[9,10,11][s]),p,tex=sc)
    for sx in (-1,1):
        PT(c,cap((M(7,sx),50),(M(9,sx),56),6,5),p)
        part(c,ell(M(9,sx),57,3.5,2),p.gold,p.gold_l,None,p.line,1)
        if s==2:
            flat(c,poly([(M(10,sx),54),(M(18,sx),48+t),(M(14,sx),55),(M(19,sx),55),(M(11,sx),58)]),p.gold,p)
    part(c,ell(32,48,6,8),p.belly,None,p.belly_d,None,1)
    for y in (45,49,53): c.pxs([(x,y) for x in range(28,37)],p.belly_d)
    for sx in (-1,1):  # bờm
        for i,(x,y) in enumerate([(19,-8),(22,1),(18,10)][:s+1]):
            flat(c,poly([(M(7,sx),hy-6),(M(x,sx),hy+y+(t if i else 0)),(M(x-6,sx),hy+y+2),(M(x-3,sx),hy+y+6),(M(7,sx),hy+8)]),p.mane if i!=1 else p.mane_d,p)
    for sx in (-1,1):
        L=[4,10,14][s]
        br=[((M(5,sx),hy-7),(M(8,sx),hy-7-L),3,2)]
        if s: br.append(((M(7,sx),hy-7-L*.5),(M(15,sx),hy-7-L*.8),3,1))
        if s==2: br.append(((M(8,sx),hy-6-L),(M(13,sx),hy-12-L),2,1))
        horn(c,br,p.gold,p.gold_l,p)
    for sx in (-1,1): PT(c,poly([(M(9,sx),hy-4),(M(17,sx),hy-10),(M(12,sx),hy+1)]),p)
    PT(c,ell(32,hy,11,10),p)
    part(c,ell(32,hy+6,8,5),p.belly,None,p.belly_d,None,1)
    for sx in (-1,1):
        c.px(M(3,sx),hy+4,p.line)
        if s: c.pxs([(M(x,sx),hy+y) for x,y in [(8,6),(10,7),(12,7),(13,6+t),(14,5+t)]],p.gold)
    flat(c,poly([(32,hy-10-[2,6,8][s]),(29,hy-6),(32,hy-3),(35,hy-6)]),p.gold_l,p)
    return c,dict(ex=6,ey=hy-1,my=hy+7,mx=32)

def tiger(s,t):
    p=G.P['tiger'];c=Canvas();hy=[31,29,28][s];r=[13,13,14][s]
    tail=[(44,52),(54,50),(56,40),(52,34)] if s==0 else [(44,52),(57,50),(59,34),(52,24)]
    for i in range(3):
        PT(c,cap(tail[i],tail[i+1],7,6),p)
        mx,my=tail[i+1]; c.fill(cap((mx-3,my),(mx+3,my-1),2,2),p.stripe)
    ex,ey=tail[-1]; flat(c,poly([(ex-3,ey),(ex-5,ey-8+t),(ex-1,ey-5),(ex+1,ey-12-t),(ex+3,ey-4),(ex+7,ey-7),(ex+3,ey+1)]),p.bolt,p)
    if s==2:  # hào quang sét
        for sx in (-1,1):
            flat(c,poly([(M(10,sx),36),(M(23,sx),20+t),(M(20,sx),28),(M(31,sx),23),(M(22,sx),38),(M(26,sx),37),(M(14,sx),47)]),p.bolt,p)
            c.fill(poly([(M(13,sx),37),(M(21,sx),27+t),(M(19,sx),32),(M(26,sx),28),(M(17,sx),40)]),p.bolt_w)
    PT(c,ell(32,47,[11,13,14][s],[10,10,11][s]),p)
    for sx in (-1,1):
        for y in (42,47): c.fill(poly([(M(14,sx),y-2),(M(7,sx),y),(M(14,sx),y+2)]),p.stripe)
    for sx in (-1,1):
        PT(c,cap((M(8,sx),49),(M(9,sx),55),8,8),p); PT(c,ell(M(9,sx),56,5,3),p)
        c.pxs([(M(9,sx)+k,y) for k in (-2,1) for y in (56,57)],p.line)
        c.fill(cap((M(12,sx),50),(M(8,sx),51),1.6,1.6),p.stripe)
    if s: c.fill(poly([(34,42),(28,50),(32,49),(29,55),(37,46),(33,47)]),p.gold)
    for sx in (-1,1):
        PT(c,poly([(M(r-1,sx),hy-3),(M(r,sx),hy-r-3),(M(4,sx),hy-r+4)]),p); c.fill(poly([(M(r-3,sx),hy-6),(M(r-2,sx),hy-r),(M(7,sx),hy-r+3)]),p.stripe)
    if s:
        for sx in (-1,1): PT(c,poly([(M(r-2,sx),hy-3),(M(r+7,sx),hy+2),(M(r+1,sx),hy+3),(M(r+5,sx),hy+9),(M(r-6,sx),hy+9)]),p)
    PT(c,ell(32,hy,r,r-2),p)
    for sx in (-1,1):
        for y,L in [(hy-5,6),(hy+3,6)]: c.fill(poly([(M(r,sx),y-1),(M(r-L,sx),y+1),(M(r,sx),y+2)]),p.stripe)
        c.fill(poly([(M(10,sx),hy-9),(M(4,sx),hy-5),(M(5,sx),hy-7)]),p.stripe)
    # chữ Vương
    for y,w in [(hy-10,3),(hy-8,2),(hy-6,3)]: c.pxs([(32+k,y) for k in range(-w,w+1)],p.gold if s==2 else p.stripe)
    c.pxs([(32,y) for y in range(hy-10,hy-5)],p.gold if s==2 else p.stripe)
    part(c,ell(32,hy+6,8,5),p.base,p.light,None,None,1)
    c.fill(poly([(29,hy+3),(35,hy+3),(32,hy+6)]),p.nose)
    return c,dict(ex=6.5,ey=hy-1,my=hy+8,mx=32,fang=s>0)

def turtle(s,t):
    p=G.P['turtle'];c=Canvas();cy=[40,37,36][s];rx=[18,23,26][s];ry=[15,18,20][s]
    if s==2:  # núi đá, linh thạch trên mai
        for x,h,w in [(14,12,6),(50,12,6),(21,15,5),(43,15,5)]:
            flat(c,poly([(x-w,cy-6),(x-1,cy-6-h),(x+2,cy-9-h*.6),(x+w,cy-6)]),p.rock,p)
            flat(c,poly([(x-2,cy-7-h*.7),(x,cy-12-h),(x+2,cy-7-h*.7),(x,cy-4-h*.7)]),p.gem,p)
    def hexes(c_,m):
        for y,x in zip(*np.nonzero(m)):
            row=y//6; off=(row%2)*4
            if y%6==0 or (x+off)%8==0: c_.a[y,x]=p.dark
            elif y%6==1: c_.a[y,x]=p.light
    PT(c,ell(32,cy,rx,ry),p,band=2,tex=hexes)
    if s:
        for a in range(150,391,30 if s==2 else 40):
            x=32+rx*math.cos(math.radians(a)); y=cy+ry*math.sin(math.radians(a))
            dx,dy=math.cos(math.radians(a)),math.sin(math.radians(a))
            flat(c,poly([(x-dy*3,y+dx*3),(x+dx*5,y+dy*5),(x+dy*3,y-dx*3)]),p.light,p)
    part(c,ell(32,cy+ry-4,rx+1,4),p.base,p.light,p.dark,p.line,1)
    for x in range(32-rx+4,32+rx-2,7): c.fill(ell(x,cy+ry-4,1.5,1.5),p.gem)
    for sx in (-1,1):
        part(c,cap((M(rx-8,sx),49),(M(rx-4,sx),55),9,9),p.skin,p.skin_l,p.skin_d,p.line,1)
        c.pxs([(M(rx-4,sx)+k,y) for k in (-3,0,3) for y in (58,59)],p.belly)
    part(c,ell(32,49,9,8),p.belly,None,p.base,p.line,1)
    for y in (46,50,54): c.pxs([(x,y) for x in range(25,40)],p.dark)
    hy=[35,33,33][s]
    part(c,ell(32,hy,[11,11,11][s],10),p.skin,p.skin_l,p.skin_d,p.line,1)
    part(c,ell(32,hy+5,8,4),p.belly,None,p.base,None,1)
    for sx in (-1,1):
        c.px(M(2,sx),hy+3,p.line)
        if s: flat(c,poly([(M(3,sx),hy-7),(M(12,sx),hy-9),(M(14,sx),hy-13-s),(M(10,sx),hy-5)]),p.base,p)
        if s==2: part(c,cap((M(7,sx),hy+6),(M(12,sx),hy+13+t),2.4,1),G.WHITE,None,None,p.line,1)
    if s: flat(c,poly([(32,hy-11),(29,hy-7),(32,hy-4),(35,hy-7)]),p.gem,p)
    return c,dict(ex=6,ey=hy-1,my=hy+6,mx=32)

def pegasus(s,t):
    p=G.P['pegasus'];c=Canvas();hy=[29,25,23][s]
    for k,(x,y) in enumerate([(52,44),(58,38),(61,30)][:s+1]):
        flat(c,poly([(40,48),(x-4,y-4+t),(x+2,y),(x-3,y+2),(x+1,y+10),(42,56)]),p.mane if k%2==0 else p.mane_l,p)
    for sx in (-1,1):
        if s==0: PT(c,ell(M(15,sx),42-t*2,7,4,sx*-30),p,col=p.wing); continue
        tips=[(24,22),(29,29),(28,36),(23,43)] if s==1 else [(28,4),(32,13),(32,23),(30,33),(25,41)]
        cols=[p.wing_d,p.wing_d,p.wing_m,p.wing_m,p.wing][-len(tips):]
        for (x,y),col in zip(tips,cols):
            flat(c,poly([(M(7,sx),38),(M(x-9,sx),y+4+t),(M(x,sx),y+t),(M(x-2,sx),y+6+t),(M(9,sx),47)]),col,p)
        PT(c,cap((M(8,sx),41),(M(18,sx),29+t-s*3),6,3),p,col=p.light)
    PT(c,ell(32,45,[10,10,11][s],[9,10,11][s]),p)
    for sx in (-1,1):
        PT(c,cap((M(6,sx),49),(M(7,sx),55),6,4),p)
        part(c,ell(M(7,sx),57,3.5,2),p.gold,p.gold_l,None,p.line,1)
    if s==2: part(c,poly([(24,41),(32,48),(40,41),(37,39),(32,43),(27,39)]),p.gold,p.gold_l,None,p.line,1)
    for sx in (-1,1): PT(c,poly([(M(4,sx),hy-7),(M(9,sx),hy-17),(M(11,sx),hy-5)]),p)
    for sx in (-1,1):
        flat(c,poly([(M(5,sx),hy-8),(M(13,sx),hy-4),(M([14,18,21][s],sx),hy+[4,10,14][s]+t),(M(10,sx),hy+8),(M([10,13,14][s],sx),hy+[10,16,20][s]),(M(6,sx),hy+8)]),p.mane if sx<0 else p.mane_d,p)
    PT(c,ell(32,hy,10,10),p); PT(c,ell(32,hy+8,7,6),p)
    for sx in (-1,1): c.fill(ell(M(3,sx),hy+9,1,1.4),p.line)
    for dx,dy in [(-5,5),(0,8),(5,4)][:s+1]:
        flat(c,poly([(29+dx*.3,hy-10),(32+dx+t,hy-10+dy),(35+dx*.3,hy-9)]),p.mane_l,p)
    if s==2: flat(c,poly([(30,hy-10),(32,hy-22),(34,hy-10)]),p.gold,p)
    return c,dict(ex=5.5,ey=hy,my=hy+12,mx=32)

LEG=[('phoenix','fire'),('dragon','water'),('qilin','wood'),('tiger','electric'),('turtle','earth'),('pegasus','wind')]
G.DRAW.update(phoenix=phoenix,dragon=dragon,qilin=qilin,tiger=tiger,turtle=turtle,pegasus=pegasus)

def eye(c,x,y,mode,side,col,s,line):
    x,y=int(round(x)),int(round(y))
    if mode in ('open','angry'):
        rows=['.LLL.','LWIIL','LIKIL','.LLL.']
        cm={'L':line,'W':G.WHITE,'I':col,'K':G.EYE}
        for j,r in enumerate(rows):
            for i,ch in enumerate(r):
                if ch in cm: c.px(x-2+i,y-1+j,cm[ch])
        if s>0 or mode=='angry':  # mày xếch: ngầu
            c.pxs([(x+side*k,y-2-(1 if k>0 else 0)-(1 if k>2 else 0)) for k in range(-1,4)],line)
    else: G.eye(c,x,y,mode,side)

def render(key,s,pose):
    dx,dy,sy,lean,t,em,mm=G.CFG[pose]
    if pose=='attack': dx=1
    c,f=G.DRAW[key](s,t); p=G.P[key]
    k=Canvas(); k.a=G.xform(c.a,dx,dy,sy,lean)
    ay=lambda y:G.GY+(y-G.GY)*sy+dy; ax=lambda x,y:x+dx+lean*(G.GY-y)/30
    for side in (-1,1): eye(k,ax(32+side*f['ex'],f['ey']),ay(f['ey']),em,side,p.eye,s,p.line)
    mx,my=ax(f['mx'],f['my']),ay(f['my'])
    if not f.get('nomouth') or mm=='open': G.mouth(k,mx,my,mm)
    if f.get('fang') and em in ('open','angry'): k.pxs([(mx-2,my+1),(mx-2,my+2),(mx+2,my+1),(mx+2,my+2)],G.WHITE)
    if pose=='sleep': G.zed(k,46,10,5); G.zed(k,53,4,4)
    if pose in ('happy','win'):
        for a in [(8,10,2),(56,8,3),(52,22,1)]: G.star(k,*a[:2],a[2],hexc('#fff3a0'))
    if pose=='eat': k.fill(ell(mx+9,my,3.4,3.4),hexc('#e8344a'))
    if pose=='attack': fx_attack(k,key)
    if pose=='hurt':
        m=k.a[...,3]>0; k.a[m,:3]=(k.a[m,:3]*.65+89).astype(np.uint8)
    return k.image()

def fx_attack(k,key):
    O=lambda h:hexc(h)
    if key=='phoenix':
        for x,y,r,col in [(52,44,6,'#e8392b'),(53,44,4,'#ff8a1f'),(54,44,2,'#fff0a0'),(45,49,3,'#ff8a1f'),(58,36,2,'#ffc233')]: k.fill(ell(x,y,r,r),O(col))
    elif key=='dragon':
        k.fill(poly([(36,38),(63,42),(63,56)]),O('#35b8f0')); k.fill(poly([(36,38),(63,46),(63,52)]),O('#e8fbff'))
        for x,y in [(58,38),(62,59),(52,54)]: k.fill(ell(x,y,2,2),O('#8fe8ff'))
    elif key=='qilin':
        for x,y,a in [(52,36,-30),(57,46,10),(49,54,35),(60,28,-55)]: k.fill(ell(x,y,6,2.2,a),O('#b6ef4a')); k.fill(ell(x,y,4,.8,a),O('#ffffd0'))
    elif key=='tiger':
        for o in (0,6,12): k.fill(poly([(48+o*.7,28+o*.4),(63,40+o),(60,40+o),(46+o*.7,31+o*.4)]),O('#62dcff')); k.pxs([(x,int(31+o*.6+(x-48)*.8)) for x in range(50,61)],G.WHITE)
    elif key=='turtle':
        for x,y,h in [(50,58,12),(56,59,18),(62,59,10)]: k.fill(poly([(x-4,y),(x,y-h),(x+3,y)]),O('#8a6a48')); k.fill(poly([(x-1,y-h*.3),(x,y-h),(x+1,y-h*.3)]),O('#ffd95a'))
    elif key=='pegasus':
        for r in (8,13,18):
            for a in range(-55,56,3):
                x=44+r*math.cos(math.radians(a)); y=40+r*math.sin(math.radians(a)); k.px(x,y,O('#a6fff0')); k.px(x-1,y,O('#3fd6c6'))
