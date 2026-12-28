import sys
from PIL import Image
# cherche le rectangle blanc+gris de la barre dans une capture et le mesure
for a in sys.argv[1:]:
    f,part,gris=a.split(',');im=Image.open(f).convert('RGB');W,H=im.size;p=im.load();g=tuple(bytes.fromhex(gris))
    ok=lambda c:c==(255,255,255) or c==g
    best=(0,)
    rows={}
    for y in range(H):
        x=0
        while x<W:
            if ok(p[x,y]):
                s=x
                while x<W and ok(p[x,y]): x+=1
                if x-s>200: rows[y]=(s,x)
            x+=1
    ys=sorted(rows);s=set(rows.values());assert len(s)==1 and ys[-1]-ys[0]+1==len(ys),(s,ys)
    l,r=s.pop();k=(r-l)/128;w=sum(p[x,ys[0]]==(255,255,255) for x in range(l,r))
    print(f,'barre',r-l,'x',len(ys),'= 128 x',len(ys)/k,'points ; plein',w/k,'attendu',int(128*float(part)))
