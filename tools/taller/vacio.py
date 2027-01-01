import sys;k,n=int(sys.argv[1]),int(sys.argv[2]);sys.argv=sys.argv[:1]
from negro2 import A as TT
from lanza3 import *
import time
meta={}
for l in open('../mundo/metas.txt'): a=l.split();meta.setdefault(int(a[0],16) ,(int(a[1]),int(a[2])))
out=open('vac%d.txt'%k,'w');t0=time.time();O=(C.c_int*64)();Z=(C.c_int*64)()
def fondos():
    c.orden(Z);O[0]=Z[8];O[1]=Z[9];O[2]=Z[4]|Z[6]<<1;O[3]=Z[5]|Z[7]<<1;O[4]=Z[0]
s=lambda a:(u(e,a)+32768)%65536-32768
def capa(ram,vram,pal,l,base,q):
    W_,H=s(0x826+2*l),s(0x82a+2*l)
    if W_<16 or H<16: return None,(W_,H)
    t=np.frombuffer(vram,'<u2')
    at=s(0x832+2*l)&0xffff;bt=s(0x83a+2*l)&0xffff
    R=np.frombuffer(ram,np.uint8);w16=lambda a:R[a].astype(int)|R[a+1].astype(int)<<8
    ys,xs=np.mgrid[q[1]//8:q[3]//8,q[0]//8:q[2]//8];x=xs*8%W_;y=ys*8%H
    b=w16((at+((y>>4)*(W_>>4)+(x>>4))*2)&0xfffe)&0x1ff
    w=w16((bt+b*8+(y>>3&1)*4+(x>>3&1)*2)&0xfffe)
    px=np.zeros(w.shape+(8,8),int)
    for r in range(8):
        rr=np.where(w>>15&1,7-r,r);a=base+(w&1023)*16
        p=t[(a+rr)&0x7fff].astype(int);p2=t[(a+rr+8)&0x7fff].astype(int)
        for c_ in range(8):
            b_=np.where(w>>14&1,c_,7-c_);px[...,r,c_]=(p>>b_&1)|(p>>(b_+8)&1)<<1|(p2>>b_&1)<<2|(p2>>(b_+8)&1)<<3
    lum=pal[((w>>10&7)*16)[...,None,None]+px]; lum=np.where(px==0,-1,lum)
    return lum.transpose(0,2,1,3).reshape(w.shape[0]*8,-1),(W_,H)
for m in sorted(int(x[0],16) for x in TT if x[3]-x[1]>=342 and x[0]!='0x2')[k::n]:
  try:
    go(e,m,*meta[m],120)
    fondos()
    if u(e,0x47e)!=m or O[4]!=1: print(hex(m),'no',hex(u(e,0x47e)),list(O),file=out);continue
    q=(s(0x874),s(0x876),s(0x878),s(0x87a));ram=bytes(e.ram[:0x20000]);vram=C.string_at(c.dsnes_vram(),65536);g=np.frombuffer(C.string_at(c.dsnes_cgram(),256),'<u2').astype(int)
    pal=np.maximum(np.maximum(g&31,g>>5&31),g>>10&31);sw=e.ram[0x86a]>>7&1
    a,d0=capa(ram,vram,pal,0,O[sw],q);b,d1=capa(ram,vram,pal,1,O[1-sw],q)
    v=a>1; fondo=pal[0]>1
    if b is not None: v1=b>1
    V=v.copy()
    if b is not None and O[2+(1-sw)]: V|=v1
    def lad(V):
        X=np.where(V.sum(0)>3)[0];Y=np.where(V.sum(1)>3)[0]
        return (X[0],V.shape[1]-1-X[-1],Y[0],V.shape[0]-1-Y[-1]) if len(X) else (0,0,0,0)
    print(hex(m),*q,*lad(V),'|',*lad(v),'|',*(d0+d1),int(fondo),O[2],O[3],sw,file=out,flush=True);Image.fromarray((V*255).astype(np.uint8)).save('caja/v%03x.png'%m)
  except Exception as x: print(hex(m),'ERR',repr(x),file=out,flush=True)
print('fin',time.time()-t0,file=out)
