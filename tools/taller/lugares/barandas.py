# barandas.py: todo lo que va por delante (barandas, pasamanos, remates) en las torres, dibujado de una sola manera sobre lo pintado debajo
import sys,pickle,os,numpy as np
from scipy.ndimage import gaussian_filter,binary_closing,binary_dilation,binary_erosion,label
from mira import claves,C
MAPAS=range(0x101,0x106)
def epx(a):
    p=np.pad(a,1,'edge');P=p[1:-1,1:-1];U,D,L,R=p[:-2,1:-1],p[2:,1:-1],p[1:-1,:-2],p[1:-1,2:];o=a.repeat(2,0).repeat(2,1)
    o[::2,::2]=np.where((L==U)&(L!=D)&(U!=R),U,P);o[::2,1::2]=np.where((U==R)&(U!=L)&(R!=D),R,P);o[1::2,::2]=np.where((D==L)&(D!=R)&(L!=U),L,P);o[1::2,1::2]=np.where((R==D)&(R!=U)&(D!=L),D,P);return o
def mapa(m,d,j): return np.fromfile('%s/%03X.%d'%(d,m,j),'<u4').reshape(C[m][1]*16,C[m][0]*16)
def capa(m):
    z,a=mapa(m,'vis',0)&0xffffff,mapa(m,'visn',1)&0xffffff;d=z!=a;d=binary_closing(np.pad(d,2),np.ones((3,3)))[2:-2,2:-2];return z,a,d
def dibuja(a,d,textura):
    """a: puntos del juego, d: cuales son de delante -> color y cuanto, x4"""
    g=lambda f,s:gaussian_filter(f.astype(np.float32),s)
    s=np.where(d,a|1<<24,0).astype('u4');e=epx(epx(s));op=(e>>24>0).astype(np.float32);col=np.stack([e>>t&255 for t in (0,8,16)],-1)*op[...,None]
    w=g(op,1.1);c=np.stack([g(col[...,t],1.1) for t in range(3)],-1)/np.maximum(w,1e-3)[...,None];al=np.clip((w-.5)*3.2+.5,0,1)
    L=c.mean(-1);w2=np.maximum(g(op,2.6),1e-3);borr=np.stack([g(c[...,t]*op,2.6) for t in range(3)],-1)/w2[...,None]
    c=c+(c-borr)*.9                                             # los cantos, vivos
    G=np.hypot(np.diff(L,axis=0,prepend=L[:1]),np.diff(L,axis=1,prepend=L[:,:1]));oscuro=np.clip((g(G,.6)-15)/22,0,1)*np.clip((150-L)/90,0,1)
    dentro=np.clip((g(op,1.5)-.5)*2,0,1);tinta=np.clip(1-dentro*1.9,0,1)   # la raya de alrededor
    k=np.clip(tinta*.85+oscuro*.5,0,.88)[...,None]
    H,W=al.shape;t=np.tile(textura,(H//textura.shape[0]+1,W//textura.shape[1]+1))[:H,:W]
    c=c*(1+t[...,None])*(1-k)+np.array([24,20,22])*k
    c=np.where(c>200,200+(c-200)*.55,c)
    return c.clip(0,255),al
def textura(A,I):
    b=A[I[0x44228557]][...,:3].astype(np.float32).mean(-1);h=gaussian_filter(b,.5,mode='wrap')-gaussian_filter(b,1.8,mode='wrap');return np.clip(h/110,-.1,.07)
if __name__=='__main__':
    ent,sal=sys.argv[1:3];K,F=pickle.load(open(ent+'.pkl','rb'));I={k:i for i,k in enumerate(K)};A=np.load(ent+'.npy');T=textura(A,I);B={};S=set();cu={}
    for m in MAPAS:
        z,a,d=capa(m);cz=claves(mapa(m,'vis',0)).reshape(C[m][1],C[m][0]);ca=claves(mapa(m,'visn',1)).reshape(C[m][1],C[m][0]);c,al=dibuja(a,d,T);n=0
        v=(z!=a).reshape(C[m][1],16,C[m][0],16).any((1,3))
        for y,x in zip(*np.where(v)):
            k=int(ca[y,x]);q=int(cz[y,x])
            if k in B or k not in I or q not in I or k==q: S|={k} if k not in I else set();continue
            s=np.s_[y*64:y*64+64,x*64:x*64+64];l=al[s][...,None];b=A[I[q]]
            if b[...,3].min()<255: continue
            B[k]=(b[...,:3]*(1-l)+c[s]*l).clip(0,255).round().astype('u1');n+=1
        cu['%X'%m]=n
    print(cu,'sin sitio',len(S))
    for k,b in B.items(): A[I[k]][...,:3]=b
    np.save(sal+'.npy',A);pickle.dump((K,F),open(sal+'.pkl','wb'))
