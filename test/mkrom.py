# ROM de test maison (aucun octet Namco) : programme Z80 + tuiles
import zipfile
code=bytearray(4096)
def at(a,b): code[a:a+len(b)]=bytes(b)
at(0,[0xF3,0x31,0xF0,0x4F,0xED,0x5E,0x3E,0x0F,0xED,0x47,0x3E,0x00,0xD3,0x00,  # DI;SP;IM2;I=0F;OUT(0),0
 0x21,0,0x40,0x11,1,0x40,0x01,0xFF,3,0x36,0,0xED,0xB0,                 # vram=0
 0x21,0,0x44,0x11,1,0x44,0x01,0xFF,3,0x36,1,0xED,0xB0,                 # couleur=1
 0x3E,1,0x32,0xA0,0x43, 0x32,0x40,0x40,                                 # F en haut a gauche / bas-droite
 0xAF,0x32,0,0x4C, 0x3E,1,0x32,1,0x50,0x3E,15,0x32,0x55,0x50,0x3E,4,0x32,0x52,0x50,0x3E,0,0x32,0x45,0x50, # son voix 1
 0x3E,(3<<2),0x32,0xF2,0x4F,0x3E,2,0x32,0xF3,0x4F,0x3E,128,0x32,0x62,0x50,0x3E,144,0x32,0x63,0x50, # sprite 1
 0x3E,1,0x32,0,0x4E,0x3E,3,0x32,0x6F,0x4E,0x3E,0x10,0x32,0x71,0x4E, 0x3E,1,0x32,0,0x50,0xFB, 0x18,0xFE])                                     # int on, EI, boucle
at(0xF00,[0x00,0x0E]) # vecteur -> 0E00
at(0xE00,[0xF5,0xAF,0x32,0,0x50, 0x3A,0,0x4C,0x3C,0x32,0,0x4C, 0x3A,0,0x50,0x32,1,0x4C, 0x3A,0x40,0x50,0x32,2,0x4C, 0x3E,1,0x32,0,0x50,0xF1,0xFB,0xED,0x4D])
def enc(img,ox): # 8x8 portrait -> 16 octets
    b=[0]*16
    for r in range(8):
        for c in range(8):
            v=img[r][c]
            if not v: continue
            x,y=r,7-c # paysage
            i=(8 if x<4 else 0)+y; k=x&3
            if v&1: b[i]|=1<<(3-k)
            if v&2: b[i]|=1<<(7-k)
    return b
F=["33333330","30000000","30000000","33333000","20000000","20000000","20000000","20000000"]
g=bytearray(4096); g[16:32]=bytes(enc([[int(c) for c in l] for l in F],0))
from PIL import Image,ImageDraw,ImageFont
import sys
ft=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf',9)
for t,ch in [(0x41+i,chr(65+i)) for i in range(26)]+[(0x30+i,str(i)) for i in range(10)]+[(0x5B,'!'),(0x3A,'/'),(0x3B,'-'),(0x25,'.')]:
    im=Image.new('1',(8,8));ImageDraw.Draw(im).text((1,-2),ch,1,font=ft);g[t*16:t*16+16]=bytes(enc([[3*bool(im.getpixel((c,r))) for c in range(8)] for r in range(8)],0))
s=bytearray(4096);
def spr(code,im):
    for r in range(16):
        for c in range(16):
            if im.getpixel((c,r)):
                x,y=r,15-c;o=[[8,16,24,0],[40,48,56,32]][y>>3][x>>2];s[code*64+o+(y&7)]|=0x88>>(x&3)
for cc,a in ((0x2C,30),(0x2E,60),(0x30,0)):
    im=Image.new('1',(16,16));ImageDraw.Draw(im).pieslice((1,1,14,14),180+a,180-a+360,1);spr(cc,im)
# fantome maison, geant et points, pour voir la scene du menu
def two(code,f):
    b=[0]*64
    for r in range(16):
        for c in range(16):
            v=f(c,r)
            if not v: continue
            x,y=r,15-c;o=[[8,16,24,0],[40,48,56,32]][y>>3][x>>2]+(y&7);k=x&3
            if v&1:b[o]|=8>>k
            if v&2:b[o]|=128>>k
    s[code*64:code*64+64]=bytes(b)
def gh(left):
    def f(c,r):
        if (c-7.5)**2+(r-7)**2>49 and not(7<=r<14 and 1<=c<=14): return 0
        e=[(4,6),(10,6)]
        for ex,ey in e:
            if abs(c-ex)<2 and abs(r-ey)<2: return 2 if c==ex-(1 if left else 0) else 1
        return 3
    return f
for q in (0x20,0x21,0x1C,0x1D): two(q,gh(False))
for q in (0x24,0x25): two(q,gh(True))
import math
for n,a in ((0x10,.1),(0x14,.4),(0x18,.8)):
    for i in range(4):
        two(n+i,lambda c,r:3 if (c+(i&1)*16-15.5)**2+(r+(i>>1)*16-15.5)**2<230 and abs(math.atan2(r+(i>>1)*16-15.5,c+(i&1)*16-15.5))>a else 0)
for i in range(4): two(0x28+i,lambda c,r:3 if 5<=r<11 and (c//3)%2==0 else 0)
s[3*64:4*64]=bytes([0xF0]*64)
pal=bytearray(32); pal[1]=0x07;pal[2]=0x3F;pal[3]=0xC9
clut=bytearray(256); clut[4:8]=bytes([0,1,2,3]); clut[8:12]=bytes([0,1,2,3])
pal[4]=0x07;pal[5]=0xF6;pal[6]=0xF8;pal[7]=0xF0;pal[8]=0xC0;pal[9]=0x3F;pal[10]=0xFF
for a,q in ((1,4),(3,5),(5,6),(7,7),(9,9),(0x11,8),(0x16,9),(0x18,6),(0x10,10)): clut[a*4:a*4+4]=bytes([0,10,8,q])
# fruits maison : huit disques, un par sorte, dans des cases inventees (la table est lue en 3B08)
last=bytearray(4096)
for i,k in enumerate([0,1,2,2,3,3,4,4,5,5,6,6]+[7]*8):
    last[0xB08+2*i]=0x90+4*k; last[0xB09+2*i]=(1,3,5,7,9,1,3,5)[k]
for k in range(8):
    for q in range(4):
        im=[[3*((c+(0 if q&1 else 8)-7.5)**2+(r+(8 if q&2 else 0)-7.5)**2<20+5*k) for c in range(8)] for r in range(8)]
        t=0x90+4*k+q; g[t*16:t*16+16]=bytes(enc(im,0))
w=bytes((15 if i%32<16 else 0) for i in range(256))
n=dict(zip("pacman.6e pacman.6f pacman.6h pacman.6j pacman.5e pacman.5f 82s123.7f 82s126.4a 82s126.1m 82s126.3m".split(),[code,bytes(4096),bytes(4096),last,g,s,pal,clut,w,w]))
with zipfile.ZipFile('pacman.zip','w',zipfile.ZIP_DEFLATED) as z:
    for k,v in n.items(): z.writestr(k,bytes(v))
