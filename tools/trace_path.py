from PIL import Image, ImageDraw
import numpy as np, sys
from scipy import ndimage
from scipy.ndimage import uniform_filter1d
im=Image.open(sys.argv[1]).convert("RGB"); a=np.asarray(im).astype(int)
r,g,b=a[...,0],a[...,1],a[...,2]
mask=(r>170)&(g>120)&(g<190)&(b>70)&(b<150)&(r-b>50)
mask[:, 959:]=False
mask=np.pad(mask,8,mode='edge'); mask=ndimage.binary_closing(mask,iterations=3)[8:-8,8:-8]
dist=ndimage.distance_transform_edt(np.pad(mask,8,mode='edge'))[8:-8,8:-8]
y0=int(np.argmax(dist[:,3])); print("start y",y0,"half width",dist[:,3].max())
p=np.array([0.0,float(y0)]); d=np.array([1.0,0.0]); pts=[p.copy()]; R=6
for it in range(3000):
    best=None
    for ang in np.radians(np.arange(-50,51,2)):
        c,s=np.cos(ang),np.sin(ang); nd=np.array([d[0]*c-d[1]*s, d[0]*s+d[1]*c]); q=p+nd*R
        x,y=int(round(q[0])),int(round(q[1]))
        if not(0<=x<1280 and 0<=y<720): continue
        v=dist[y,x]-abs(np.degrees(ang))*0.01
        if best is None or v>best[0]: best=(v,q,nd)
    p=best[1]; d=0.7*d+0.3*best[2]; d/=np.linalg.norm(d); pts.append(p.copy())
    if p[0]>=955: break
pts=np.array(pts)
sm=np.column_stack([uniform_filter1d(pts[:,0],7,mode='nearest'),uniform_filter1d(pts[:,1],7,mode='nearest')]); sm[0]=[0,y0]
seg=np.hypot(*np.diff(sm,axis=0).T); L=np.concatenate([[0],np.cumsum(seg)])
n=int(L[-1]//24)+1; t=np.linspace(0,L[-1],n)
rs=np.column_stack([np.interp(t,L,sm[:,0]),np.interp(t,L,sm[:,1])]).round().astype(int); rs[-1][0]=960
print("length %.0f points %d"%(L[-1],len(rs)))
print(", ".join(f"{{{x},{y}}}" for x,y in rs))
gi=im.copy(); dr=ImageDraw.Draw(gi); dr.line([tuple(q) for q in rs],fill=(255,0,0),width=3)
for q in rs: dr.ellipse([q[0]-3,q[1]-3,q[0]+3,q[1]+3],fill=(0,0,255))
gi.save(sys.argv[2])
