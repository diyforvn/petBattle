'''Sinh toàn bộ sprite + atlas từ data/species.json. Chạy: python gen_sprites.py'''
import json, os
import numpy as np
from PIL import Image
from pxl import *
import gen_sprites as G, gen_legends as L, art2

HERE=os.path.dirname(os.path.abspath(__file__)); OUT=HERE+'/out'
TY=['fire','water','wood','electric','earth','wind']
OLD6={k for k,_ in L.LEG}

def big(key,pose):
    '''Thần thú 96x96, đủ 10 tư thế.'''
    dx,dy,sy,lean,t,em,mm=G.CFG[pose]
    art2.EYE_MODE=em
    a=np.array(art2.make(key)); art2.EYE_MODE='open'
    out=np.zeros_like(a); ys,xs=np.nonzero(a[...,3]); gy=92
    dx=max(-3,min(3,dx//2)); lean=lean//2
    ny=np.round(gy+(ys-gy)*sy+dy).astype(int); nx=np.round(xs+dx+lean*(gy-ys)/45).astype(int)
    ok=(ny>=0)&(ny<96)&(nx>=0)&(nx<96); out[ny[ok],nx[ok]]=a[ys[ok],xs[ok]]
    for y in range(1,95):
        hole=(out[y,:,3]==0)&(out[y-1,:,3]>0)&(out[y+1,:,3]>0); out[y,hole]=out[y-1,hole]
    c=Canvas(96,96); c.a=out
    el_col=[hexc('#'+v) for v in art2.ELC[EL[key]]]
    if pose=='attack':
        for x,y,r in [(80,62,9),(88,50,5),(86,76,4)]:
            c.fill(ell(x,y,r,r,0,96,96),el_col[0]); c.fill(ell(x,y,r*.55,r*.55,0,96,96),el_col[1])
    if pose in ('happy','win'):
        for x,y,r in [(10,12,3),(86,10,4),(84,34,2)]: G.star(c,x,y,r,hexc('#fff3a0'))
    if pose=='sleep': G.zed(c,72,14,7); G.zed(c,84,4,5)
    if pose=='eat': c.fill(ell(64,64,5,5,0,96,96),hexc('#e8344a'))
    if pose=='hurt':
        m=c.a[...,3]>0; c.a[m,:3]=(c.a[m,:3]*.65+89).astype(np.uint8)
    return c.image()

def hard_alpha(im):
    a=np.array(im); solid=a[...,3]>=128; a[...,3]=np.where(solid,255,0); a[~solid]=0
    return Image.fromarray(a)

def main():
    global EL
    data=json.load(open(HERE+'/../data/species.json',encoding='utf-8'))['species']
    EL={s['line']:TY[s['type']] for s in data}
    os.makedirs(OUT+'/sprites',exist_ok=True)
    n=len(data); P=G.POSES
    atlas=Image.new('RGBA',(64*len(P),64*(n+6)))
    new=[s for s in data if s['stage']==3 and s['line'] not in G.DRAW]
    a96=Image.new('RGBA',(96*len(P),96*len(new)))
    meta={'cell':64,'poses':P,'rows':{},'eggs':{},'egg_states':['idle','wobble_l','wobble_r','crack']}
    cache={}
    def frame(line,stage,pose):
        k=(line,stage,pose)
        if k not in cache:
            if stage==4:
                base=frame(line,3,pose)
                cache[k]=hard_alpha(art2.aura(base,EL[line],3,N=64,t=P.index(pose)/10))
            elif line in OLD6: cache[k]=L.render(line,stage-1,pose)
            elif line in G.DRAW: cache[k]=G.render(line,stage-1,pose)
            else:
                im=big(line,pose); cache['96',line,pose]=im
                cache[k]=hard_alpha(im.resize((64,64),Image.LANCZOS))
        return cache[k]
    for r,s in enumerate(data):
        for i,pose in enumerate(P):
            im=frame(s['line'],s['stage'],pose); atlas.paste(im,(i*64,r*64)); im.save(f"{OUT}/sprites/{s['art']}_{pose}.png")
        meta['rows'][str(s['id'])]=r
    for r,s in enumerate(new):
        for i,pose in enumerate(P): a96.paste(cache['96',s['line'],pose],(i*96,r*96))
    for ti,k in enumerate(TY):
        for si,state in enumerate(meta['egg_states']):
            im=G.egg(k,state); atlas.paste(im,(si*64,(n+ti)*64)); im.save(f'{OUT}/sprites/egg_{k}_{state}.png')
        meta['eggs'][str(ti)]=n+ti
    atlas.save(OUT+'/atlas.png'); json.dump(meta,open(OUT+'/atlas.json','w'))
    a96.save(OUT+'/atlas_legend96.png')
    json.dump({'cell':96,'poses':P,'rows':{str(s['id']):r for r,s in enumerate(new)}},open(OUT+'/atlas_legend96.json','w'))
    sheet=Image.new('RGBA',atlas.size,(58,62,78,255)); sheet.alpha_composite(atlas); sheet.save(OUT+'/preview_sheet.png')
    print('OK',n,'dạng x',len(P),'tư thế + 6 trứng;',len(new),'thần thú 96px')
