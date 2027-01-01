# hojas.py <horno> <salida>: árboles y hierba de los exteriores sin escalones: cada mancha, una pincelada (Kuwahara), y el contorno oscuro de antes
import sys,pickle,numpy as np
from multiprocessing import Pool
from mira import claves,C
from kuwa import suave,nitido
K,F=pickle.load(open(sys.argv[1]+'.pkl','rb'));I={k:i for i,k in enumerate(K)};A=np.load(sys.argv[1]+'.npy',mmap_mode='r');X=12
def verde(b):
    t=b[::2,::2].reshape(-1,4).astype(float);return ((t[:,1]>t[:,0]*1.02)&(t[:,1]>t[:,2]*1.25)&(t[:,3]>200)).mean()
def escalones(b): # cuánto del canto cae en la rejilla de 4: lo que delata el punto gordo
    g=b[...,:3].astype(float).mean(-1);d=abs(np.diff(g,axis=1)).sum(0);e=abs(np.diff(g,axis=0)).sum(1);t=d.sum()+e.sum();return (d[3::4].sum()+e[3::4].sum())/(t+1e-6)
def uno(v):
    i,vec=v;b=np.asarray(A[i]);g=np.zeros((192,192,3),np.float32);g[:]=b[...,:3].reshape(-1,3).mean(0)
    for n,j in enumerate(vec):
        y,x=divmod(n,3);t=b if j<0 else np.asarray(A[j]);q=t[...,3:]/255.;z=b[::-1] if x==1 else b[:,::-1];g[y*64:y*64+64,x*64:x*64+64]=t[...,:3]*q+z[...,:3]*(1-q) if (y,x)!=(1,1) else t[...,:3]
    for _ in range(2): # la raya fina que dejaba la unión con el cuadro de al lado
        for o,p in((64,1),(128,-1)):
            a_=g[o-4:o-2].mean(0) if p>0 else g[o+2:o+4].mean(0);b_=g[o+2:o+4].mean(0) if p>0 else g[o-4:o-2].mean(0);r=slice(o,o+2) if p>0 else slice(o-2,o)
            t=(a_+b_)/2;raya=(abs(a_-b_).mean(-1)<34)&(t.mean(-1)-g[r].mean(0).mean(-1)>7);g[r]=np.where(raya[None,:,None],t,g[r])
        g=g.transpose(1,0,2).copy()
    c=g[64-X:128+X,64-X:128+X];s=suave(c,4);o=(s.mean(-1)-c.mean(-1)-14).clip(0,40)/40
    s=nitido(s*(1-o[...,None]*.75)+c*o[...,None]*.75,1.2,.55)[X:-X,X:-X];return i,np.concatenate([s.round().astype('u1'),b[...,3:]],-1)
if __name__=='__main__':
    V=np.array([verde(A[i]) for i in range(len(K))]);E=np.array([escalones(A[i]) for i in range(len(K))]);ya=set()
    for m in(0xA,):
        w,h=C[m][:2];ya|={int(x) for x in np.unique(claves(np.fromfile('visn/%03X.0'%m,'<u4').reshape(h*16,w*16)))}
    print('escalones',np.percentile(E[V>.3],[5,25,50,75,95]),'los del pueblo',np.median([E[I[k]] for k in ya if k in I]))
    T={}
    for m in sorted(C):
        w,h=C[m][:2]
        for l in(0,1):
            try:k=claves(np.fromfile('visn/%03X.%d'%(m,l),'<u4').reshape(h*16,w*16))
            except Exception:continue
            ix=np.array([[I.get(int(x),-1) for x in r] for r in k]);p=np.pad(ix,1,constant_values=-1)
            if (V[ix[ix>=0]]>.3).mean()<.15: continue
            for v in np.unique(k):
                v=int(v);i=I.get(v,-1)
                if i<0 or i in T or v in ya or V[i]<.12: continue
                y,x=np.argwhere(k==v)[0];T[i]=p[y:y+3,x:x+3].ravel().tolist()
    print(len(T),'bloques');B=np.array(A)
    with Pool(2) as p:
        for i,b in p.imap_unordered(uno,T.items(),32): B[i]=b
    pickle.dump((K,F),open(sys.argv[2]+'.pkl','wb'));np.save(sys.argv[2]+'.npy',B)
