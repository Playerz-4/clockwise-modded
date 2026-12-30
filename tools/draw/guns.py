# x forward, y up, in the pet's own units; the hand is at 0,0
from PIL import Image,ImageDraw,ImageFilter
import sys
K=24; OUT=6; INK=(23,20,28,255)
def hexa(c): c=c.lstrip('#'); return tuple(int(c[i:i+2],16) for i in (0,2,4))+(255,)
class C:
    def __init__(s,x0,y0,x1,y1): s.b=(x0,y0,x1,y1); s.im=Image.new('RGBA',(int((x1-x0)*K),int((y1-y0)*K)),(0,0,0,0)); s.d=ImageDraw.Draw(s.im)
    def P(s,pts): return [((x-s.b[0])*K,(s.b[3]-y)*K) for x,y in pts]
    def poly(s,pts,c): s.d.polygon(s.P(pts),fill=hexa(c))
    def rect(s,x,y,w,h,c,r=0): a=s.P([(x,y+h),(x+w,y)]); s.d.rounded_rectangle([a[0],a[1]],r*K,fill=hexa(c))
    def disc(s,x,y,r,c): a=s.P([(x-r,y+r),(x+r,y-r)]); s.d.ellipse([a[0],a[1]],fill=hexa(c))
    def line(s,pts,w,c): s.d.line(s.P(pts),fill=hexa(c),width=int(w*K),joint='curve')
    def ring(s,x,y,rx,ry,w,c): a=s.P([(x-rx,y+ry),(x+rx,y-ry)]); s.d.ellipse([a[0],a[1]],outline=hexa(c),width=int(w*K))
    def done(s):
        a=s.im.split()[3].point(lambda v:255 if v>127 else 0); r=int(1.25*K)
        ink=a.resize((a.width//4,a.height//4)).filter(ImageFilter.MaxFilter(2*(r//4)+1)).filter(ImageFilter.GaussianBlur(1.5)).point(lambda v:255 if v>127 else 0).resize(a.size,Image.BICUBIC)
        o=Image.new('RGBA',a.size,INK[:3]+(0,)); o.paste(Image.new('RGBA',a.size,INK),(0,0),ink); o.alpha_composite(s.im)
        return o.resize((a.width*OUT//K,a.height*OUT//K),Image.LANCZOS)
def pistol(dark,mid,hi,grip,gdark):
    c=C(-8,-13,28,13)
    c.ring(8,-1.6,4.4,3.6,1.3,mid); c.line([(7.4,1),(6.6,-2.6)],1.2,dark)                      # guard, trigger
    c.poly([(-4,2.5),(4.6,2.5),(3,-4),(1.8,-10),(-5.6,-10),(-4.8,-4),(-5.4,1)],grip)              # grip
    c.poly([(-4,2.5),(-2.4,2.5),(-3.6,-9.9),(-5.6,-9.9),(-4.8,-4),(-5.4,1)],gdark)
    for i in range(4): c.line([(-2.4-.25*i,-1.2-2*i),(1.9-.35*i,-1.8-2*i)],.55,gdark)
    c.rect(-5.9,-11,8,1.7,mid,.5)
    c.poly([(-5,1.4),(21,1.4),(22,2.8),(22,4.4),(-5.6,4.4)],mid)                                   # frame
    c.rect(-6.4,4,30.4,5.8,dark,1); c.rect(-5.6,7.7,28.8,1.5,hi,.6)                              # slide
    for i in range(4): c.line([(-4.6+1.5*i,4.8),(-4+1.5*i,7.2)],.6,mid)
    c.rect(8.5,5.6,6,1.9,mid,.4); c.rect(23.2,5.2,1.6,2.8,mid,.3)                                  # ejection port, muzzle
    c.rect(-5,9.6,2.4,1.6,dark,.2); c.rect(20.4,9.6,1.6,1.5,dark,.2)
    return c.done()
def shotgun():
    c=C(-30,-13,48,13); W,WD,WH='#8a5230','#6a3c22','#b57848'
    c.poly([(-8,4.8),(-14,4),(-27,1),(-27.5,-8.4),(-24.5,-9),(-12,-2.6),(-5,-1.2),(-4,1)],W); c.poly([(-27.5,-8.4),(-24.5,-9),(-12,-2.6),(-5,-1.2),(-5.5,.2),(-13,-1),(-27.4,-6.4)],WD)
    c.line([(-25,0),(-14,2.8),(-9,3.6)],.9,WH); c.rect(-28.4,-8.6,2,9.8,'#2a2c34',.5)
    c.ring(2,-2.4,4,3.2,1.2,'#444a56'); c.line([(1.8,0),(1,-3.4)],1.1,'#2a2e38')
    c.rect(12,.2,31,2.9,'#3a404c',.8); c.rect(10,3.8,36,3.6,'#4a515e',.8); c.rect(11,6,34,.9,'#aab4c4',.4)
    c.poly([(-9,.2),(-8,6.4),(-4,7.8),(12,7.8),(13,6),(13,-.4),(-6,-1)],'#4a515e'); c.rect(-3,5.9,14,1.1,'#8f9aac',.5); c.rect(1,2.2,7,2.2,'#2a2e38',.5)
    c.rect(17,-1.8,15,5.4,W,1.4); c.rect(18,2,13,.9,WH,.4)
    for i in range(5): c.line([(19.4+2.5*i,-1),(19.4+2.5*i,1.4)],.7,WD)
    c.disc(44.4,8.2,.9,'#e8c050'); return c.done()
def mg():
    c=C(-26,-19,42,14); D,M,H='#2f343f','#474e5b','#8f9aac'
    c.poly([(-24,5.6),(-13,5),(-8,4.6),(-8,1.4),(-14,.6),(-20,-3.6),(-24,-4)],D); c.line([(-22.6,4.4),(-9,3.6)],.9,M); c.rect(-25,-4.4,2,10.4,'#1f222a',.5)
    c.poly([(-4,1),(3.4,1),(1.4,-9),(-5.6,-9)],D); c.poly([(-4,1),(-2.6,1),(-4,-9),(-5.6,-9)],'#1f222a')
    c.ring(6,-1.8,3.6,3,1.2,M); c.line([(5.6,.6),(4.8,-2.6)],1.1,D)
    c.poly([(10,1),(17,1),(18.6,-7),(21.4,-15),(15,-16.4),(12,-8)],M); c.line([(12.2,-1),(14,-8.4),(17,-15)],.8,H)
    for y in (-4,-7.4,-10.8): c.line([(12.8+(-y)*.18,y),(17.4+(-y)*.2,y+.6)],.6,D)
    c.rect(28,3.6,11.4,2.4,M,.4); c.rect(35.4,2.8,4.4,4,D,.6)
    c.rect(-9,.6,30,7,M,1); c.rect(-8,5.9,28,1.1,H,.5); c.rect(4,2.6,7,2,D,.4)
    c.rect(20,1,12,5.8,D,1)
    for i in range(3): c.rect(22+3.2*i,2.8,1.9,2.2,M,.5)
    c.rect(-6,7.4,13,1.8,D,.5); c.rect(-3,9,7,2.6,M,.8); c.rect(28.6,6.4,1.5,3.4,D,.3); return c.done()
def knife():
    c=C(-13,-7,30,7); c.rect(-11,-2.5,12.6,5,'#6b4a2e',1.6); c.rect(-10,.5,11,1.1,'#94683f',.5)
    for x in (-8,-4.6,-1.2): c.disc(x,-.4,.75,'#d8b060')
    c.poly([(2,-2.8),(19,-2.8),(24,-1),(28,2.8),(2,2.8)],'#c4ceda'); c.poly([(2,-2.8),(19,-2.8),(24,-1),(26,.8),(2,-.6)],'#eef4fa'); c.rect(.4,-4.2,2.2,8.4,'#474e5b',.7); return c.done()
SK=[('#2f343f','#474e5b','#8f9aac','#6b4a2e','#4d331f'),('#9aa6b6','#6a7688','#f0f6ff','#3a3e48','#24272f'),('#d9a21e','#a87412','#fff0a0','#5a3218','#3c200e'),('#18a8d8','#0e6a94','#b8f8ff','#1c2c40','#101a28'),('#f068b0','#b83c84','#ffd0ec','#fff0f8','#e0b8d0'),('#28a860','#177040','#a8ffcc','#3a2a1a','#261a10')]
def main(out):
    ps=[pistol(*k) for k in SK]; w,h=ps[0].size; s=Image.new('RGBA',(w*6,h))
    for i,p in enumerate(ps): s.paste(p,(w*i,0))
    r={'pistol':s,'shotgun':shotgun(),'machinegun':mg(),'knife':knife()}
    for n,i in r.items(): i.save(out+'/'+n+'.png',optimize=True); print(n,i.size)
    b=Image.new('RGBA',(1300,620),(90,110,140,255)); b.alpha_composite(s,(10,10)); y=190
    for n in ('shotgun','machinegun','knife'): b.alpha_composite(r[n],(10 if n!='knife' else 520,y if n!='knife' else 200)); y+=190 if n=='shotgun' else 0
    b.save(sys.argv[2])
main(sys.argv[1])
