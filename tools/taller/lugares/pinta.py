# pinta baldosas que nadie ha pintado con trozos de lo pintado que se le parecen
import numpy as np
from scipy.spatial import cKDTree
from PIL import Image
from prepara import mapa
L=[l.split() for l in open('trozos.lst')]
SUM=lambda a:a[...,0]*65536+a[...,1]*256+a[...,2]
_c={}
def fuente(i):
    if i not in _c:
        l=L[i];w,h=int(l[3]),int(l[4])
        o=mapa(l[0],int(l[1]),int(l[2]),w,h) if l[5]=='2' else una(l)
        p=np.fromfile(l[6],'u1').reshape(h*64,w*64,4)[...,:3];bad=np.array([int(c) for c in l[7]]).reshape(h,w)>0
        H=min(o.shape[0],h*16);_c[i]=(o[:H].astype(np.float32),p[:H*4],np.kron(bad,np.ones((16,16)))[:H]>0)
    return _c[i]
def una(l):
    a=np.asarray(Image.open('m1/%s.ppm'%l[0]).convert('RGB'));x,y=int(l[1]),int(l[2]);return a[y*16:(y+32)*16,x*16:(x+32)*16]
_pal=None
def paletas():
    global _pal
    if _pal is None: _pal=[set(np.unique(SUM(fuente(i)[0].astype(int))).tolist()) for i in range(len(L))]
    return _pal
K=6
def ventanas(a,ys,xs):   # ventana de 6x6 desde cada punto
    v=np.lib.stride_tricks.sliding_window_view(a,(K,K),(0,1));return v[ys,xs].reshape(len(ys),K*K*3)
W1=np.hanning(K+2)[1:-1];WF=np.sqrt(np.outer(W1,W1))[None].repeat(3,0).ravel().astype(np.float32)
W4=np.hanning(K*4+2)[1:-1];W4=np.outer(W4,W4)**5
class Pinta:
    def __init__(s,ids,most=260000):
        F=[];R=[]
        n=sum(fuente(i)[0].shape[0]*fuente(i)[0].shape[1] for i in ids);paso=max(1,int(np.ceil(n/most)))
        for k,i in enumerate(ids):
            o,p,b=fuente(i);h,w=o.shape[:2];ys,xs=np.mgrid[0:h-K+1,0:w-K+1];ys,xs=ys.ravel(),xs.ravel()
            m=~b[ys,xs]&~b[ys+K-1,xs+K-1]
            if o.shape[1]>200 and paso>1: m&=np.random.RandomState(1).rand(len(m))<1/paso
            ys,xs=ys[m],xs[m];F.append(ventanas(o,ys,xs)*WF);R.append(np.stack([np.full(len(ys),i),ys,xs],1))
        F=np.concatenate(F);s.R=np.concatenate(R);s.me=F.mean(0);C=np.cov((F[::7]-s.me).T);e,v=np.linalg.eigh(C);s.P=v[:,-18:].astype(np.float32);s.T=cKDTree((F-s.me)@s.P,leafsize=32)
    def zona(s,o,x0,y0,w,h):  # o: el lugar entero en puntos; la zona, en puntos
        A=np.pad(o,((8,8),(8,8),(0,0)),'edge').astype(np.float32);ys=np.arange((y0-K+1)//2*2,y0+h,2);xs=np.arange((x0-K+1)//2*2,x0+w,2);g=np.array([(y,x) for y in ys for x in xs])
        g=g[(g[:,0]>=-8)&(g[:,1]>=-8)&(g[:,0]+K<=o.shape[0]+8)&(g[:,1]+K<=o.shape[1]+8)]
        q=ventanas(A,g[:,0]+8,g[:,1]+8);d,n=s.T.query((q*WF-s.me)@s.P,eps=.3)
        M=32;out=np.zeros(((h+2*M)*4,(w+2*M)*4,3));sw=np.zeros(out.shape[:2]+(1,))+1e-9
        for (y,x),k,dd,qq in zip(g,n,d,q):
            i,sy,sx=s.R[k];oo,p,_=fuente(i);t=p[sy*4:(sy+K)*4,sx*4:(sx+K)*4].astype(float)
            c=qq.reshape(3,K,K).mean((1,2))-oo[sy:sy+K,sx:sx+K].mean((0,1));Y,X=(y-y0+M)*4,(x-x0+M)*4;ww=(W4*np.exp(-dd/60))[...,None]
            out[Y:Y+K*4,X:X+K*4]+=(t+c)*ww;sw[Y:Y+K*4,X:X+K*4]+=ww
        r=out/sw;return np.clip(r[M*4:(M+h)*4,M*4:(M+w)*4],0,255).round().astype('u1'),d.mean()
def parecidas(o,n=14,mapa_=None):   # las fuentes que más colores comparten
    c=set(np.unique(SUM(o.astype(int))).tolist());P=paletas();r=[len(c&p)/(len(p)+40)**.5+(50 if L[i][0]==mapa_ else 0) for i,p in enumerate(P)]
    return [int(i) for i in np.argsort(r)[::-1][:n]]
