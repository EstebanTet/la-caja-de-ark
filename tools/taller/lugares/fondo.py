# fondo.py <horno> <salida>: detrás de un objeto, si el juego pone el mismo suelo que al lado, el mismo suelo pintado que al lado
import sys,pickle,numpy as np
from multiprocessing import Pool
from scipy.ndimage import gaussian_filter,binary_opening
from mira import claves,C
K,F=pickle.load(open(sys.argv[1]+'.pkl','rb'));A=np.load(sys.argv[1]+'.npy');I={k:i for i,k in enumerate(K)};Q=pickle.load(open('mira3.pkl','rb'));N=len(K)
O=np.zeros((N,16,16),'u4');cuantos=np.zeros(N,int);V={}
for m in C:
    w,h,_,_=C[m]
    for k in (0,1):
        if not Q[m]>>k&1: continue
        a=np.fromfile('vis/%03X.%d'%(m,k),'<u4').reshape(h*16,w*16);c=claves(a);b=a.reshape(h,16,w,16).transpose(0,2,1,3)
        ids=np.array([I.get(int(v),-1) if v else -1 for v in c.ravel()]).reshape(h,w);s=ids>=0;O[ids[s]]=b[s]&0xffffff;u,n=np.unique(ids[s],return_counts=True);cuantos[u]+=n
        mas=u[np.argsort(-n)[:8]].tolist();p=np.pad(ids,1,constant_values=-1)
        for y,x in zip(*np.where(s)):
            d=V.setdefault(int(ids[y,x]),{})
            for g in p[y:y+3,x:x+3].ravel().tolist():
                if g>=0: d[g]=d.get(g,0)+2
            for g in mas: d[g]=d.get(g,0)+1
S=np.ones((3,3),bool)
def busca(k):
    best=(0,)
    g=[q for q,_ in sorted(V[k].items(),key=lambda e:-e[1])[:24] if cuantos[q]>cuantos[k]]
    if not g: return k,None
    e=O[g]==O[k]
    for i in np.argsort(-e.sum((1,2))):
        if e[i].sum()<max(28,best[0]): break
        z=np.pad(e[i],1,'edge');z=binary_opening(z,S)[1:-1,1:-1];n=int(z.sum())
        if n>best[0]: best=(n,g[i],z)
    return k,best if best[0]>=28 else None
if __name__=='__main__':
    # los iglús: el juego deja un cuadro liso alrededor de las cosas; aquí sigue la nieve
    for m in range(0x95,0x9C):
        w,h,_,_=C[m];c=claves(np.fromfile('vis/%03X.0'%m,'<u4').reshape(h*16,w*16)).ravel();c=c[c>0];u,q=np.unique(c,return_counts=True);suelo=A[I[int(u[q.argmax()])],...,:3].copy();
        for k in u.tolist():
            i=I.get(k,-1)
            if i>=0 and A[i,...,3].min()<255: a=A[i,...,3:]/255;A[i,...,:3]=(A[i,...,:3]*a+suelo*(1-a)).round();A[i,...,3]=255
    with Pool(4) as p: R=dict(p.imap_unordered(busca,list(V),chunksize=200))
    n=0
    for k in sorted(V,key=lambda k:-cuantos[k]):
        if not R[k]: continue
        _,g,z=R[k];M=gaussian_filter(np.kron(np.pad(z,2,'edge').astype(float),np.ones((4,4))),2.2)[8:72,8:72];M=np.clip((M-.5)*2.2,0,1)[...,None]
        A[k,...,:3]=(A[k,...,:3]*(1-M)+A[g,...,:3]*M).round();n+=1
    print('con el suelo de al lado',n,'de',N);np.save(sys.argv[2]+'.npy',A);pickle.dump((K,F),open(sys.argv[2]+'.pkl','wb'))
