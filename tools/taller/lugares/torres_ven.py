from comun import *
import pickle
from PIL import Image,ImageDraw
K,F=pickle.load(open('fin15.pkl','rb'));A=np.load('fin15.npy',mmap_mode='r');I={int(k):i for i,k in enumerate(K)}
Q=pickle.load(open('mira3.pkl','rb'))
def todo(m):
    return [(capa(m,l),claves(capa(m,l))) for l in(0,1) if Q.get(m,3)>>l&1]
def ventana(m,n=1,bw=10,bh=7,visto=None):
    L=todo(m);h,w=L[0][1].shape;best=[];visto=set() if visto is None else visto
    for _ in range(n):
        q=(-1,0,0)
        for y in range(0,max(1,h-bh+1)):
            for x in range(0,max(1,w-bw+1)):
                s=set().union(*[np.unique(c[y:y+bh,x:x+bw]).tolist() for _,c in L]);v=len(s-visto)
                if v>q[0]: q=(v,x,y,s)
        best.append(q[:3]);visto|=q[3]
    return L,best
def pinta(L,x,y,bw=10,bh=7):
    o=np.zeros((bh*16,bw*16,3),'u1');p=np.zeros((bh*64,bw*64,3))
    for a,k in L:
        for j in range(bh):
            for i in range(bw):
                if y+j>=k.shape[0] or x+i>=k.shape[1]: continue
                b=a[(y+j)*16:(y+j)*16+16,(x+i)*16:(x+i)*16+16];M=(b>>24)>0;O=o[j*16:j*16+16,i*16:i*16+16];O[M]=rgb(b)[M]
                P=p[j*64:j*64+64,i*64:i*64+64];n=I.get(int(k[y+j,x+i]))
                if n is None:
                    R=np.repeat(np.repeat(rgb(b),4,0),4,1);MM=np.repeat(np.repeat(M,4,0),4,1);P[MM]=R[MM]
                else: q=A[n].astype(float);e=q[...,3:]/255;P[:]=P*(1-e)+q[...,:3]*e
    return o,p.astype('u1')
