import sys;AA=[int(x,16) for x in sys.argv[1:]];sys.argv=sys.argv[:1]
from lanza3 import *
src=open('vacio.py').read();exec(src[src.index('def capa'):src.index('for m in sorted')].replace('lum=pal[((w>>10&7)*16)[...,None,None]+px]; lum=np.where(px==0,-1,lum)','lum=((w>>10&7)*16)[...,None,None]+px; lum=np.where(px==0,-1,lum)'))
s=lambda a:(u(e,a)+32768)%65536-32768
O=(C.c_int*64)()
meta={}
for l in open('../mundo/metas.txt'): a=l.split();meta.setdefault(int(a[0],16) ,(int(a[1]),int(a[2])))
def plano(m):
    go(e,m,*meta[m],120);c.orden(O);q=(s(0x874),s(0x876),s(0x878),s(0x87a));ram=bytes(e.ram[:0x20000]);vram=C.string_at(c.dsnes_vram(),65536);g=np.frombuffer(C.string_at(c.dsnes_cgram(),256),'<u2').astype(int)
    rgb=np.stack([g&31,g>>5&31,g>>10&31],-1)*8;sw=e.ram[0x86a]>>7&1
    a,_=capa(ram,vram,None,0,O[8+sw],q);b,_=capa(ram,vram,None,1,O[9-sw],q)
    A=rgb[np.maximum(a,0)];
    if b is not None: A=np.where((a<0)[...,None],rgb[np.maximum(b,0)],A)
    return A.astype(np.uint8),q
if __name__=='__main__':
    for m in AA: A,q=plano(m);Image.fromarray(A).save('plano%x.png'%m);print(hex(m),q,A.shape)
