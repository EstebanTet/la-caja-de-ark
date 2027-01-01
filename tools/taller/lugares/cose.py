# cose.py <horno> <salida>: que cada bloque siga en los de al lado
import sys,pickle,numpy as np
from scipy.ndimage import gaussian_filter1d
from mira import claves,C
K,F=pickle.load(open(sys.argv[1]+'.pkl','rb'));A=np.load(sys.argv[1]+'.npy');I={k:i for i,k in enumerate(K)};Q=pickle.load(open('mira3.pkl','rb'));N=len(K)
O=np.zeros((N,16,16,3),'f4');HU=np.zeros((N,16,16),bool);P={0:[],1:[]};planos={};PC=[]   # parejas: 0 al lado, 1 debajo
for m in C:
    w,h,_,_=C[m]
    for k in (0,1):
        if not Q[m]>>k&1: continue
        a=np.fromfile('vis/%03X.%d'%(m,k),'<u4').reshape(h*16,w*16);c=claves(a);b=a.reshape(h,16,w,16).transpose(0,2,1,3);ids=np.full((h,w),-1)
        rgb=np.stack([b>>s&255 for s in (0,8,16)],-1);hue=(b>>24==0).any((2,3))
        for y in range(h):
            for x in range(w):
                v=int(c[y,x])
                if v: ids[y,x]=I.get(v,-1)
                elif not hue[y,x]:
                    col=tuple(rgb[y,x,0,0].tolist());ids[y,x]=planos.setdefault(col,N+len(planos))
        for y,x in zip(*np.where((ids>=0)&(ids<N))): O[ids[y,x]]=rgb[y,x];HU[ids[y,x]]=b[y,x]>>24==0
        for d,(l,r) in enumerate(((ids[:,:-1],ids[:,1:]),(ids[:-1],ids[1:]))):
            s=(l>=0)&(r>=0)&((l<N)|(r<N));P[d].append(np.stack([l[s],r[s]],1))
n=len(planos);col=np.array(list(planos),'f4').reshape(n,3);print(N,'bloques',n,'planos')
X=A[...,:3].astype('f4');i=np.where(HU);O[i]=X.reshape(N,16,4,16,4,3).mean((2,4))[i];OO=np.concatenate([O,np.broadcast_to(col[:,None,None],(n,16,16,3))])
PP=[np.unique(np.concatenate(P[d]),axis=0,return_counts=True) for d in (0,1)]
def lado(Z,ids,s,g):   # la línea del canto: 0 izq 1 der 2 arriba 3 abajo
    return Z[ids][:,:,:g].mean(2) if s==0 else Z[ids][:,:,-g:].mean(2) if s==1 else Z[ids][:,:g].mean(1) if s==2 else Z[ids][:,-g:].mean(1)
def mide(X):
    t=[]
    for d in (0,1):
        p,c=PP[d];s=(p<N).all(1);p=p[s];a=lado(X,p[:,0],1+2*d,1);b=lado(X,p[:,1],2*d,1);o=abs(lado(OO,p[:,0],1+2*d,1)-lado(OO,p[:,1],2*d,1)).mean((1,2));q=o<25;t.append(abs(a-b).mean((1,2))[q].mean())
    return t
print('salto en los cantos',mide(X))
# primero, las bandas que la lámina traía en los cantos y el juego no tiene
from scipy.ndimage import zoom
for eje in (1,2):
    o=O.mean(3-eje);o=np.repeat(o,4,1);o=gaussian_filter1d(o,2,axis=1,mode='nearest');x=X.mean(3-eje);e=(o-o[:,12:52].mean(1,keepdims=True))-(x-x[:,12:52].mean(1,keepdims=True))
    i=np.arange(64);cae=np.clip(1-np.maximum(np.minimum(i,63-i)-6,0)/5,0,1)[None,:,None];e=np.sign(e)*np.maximum(abs(e)-3,0)*cae;e=np.clip(e,-45,45)
    e*=(O.any((1,2,3)))[:,None,None];X+=e[:,:,None] if eje==1 else e[:,None]   # de los que no están quietos en ningún sitio no se sabe
print('sin bandas',mide(X))
t=np.arange(64);corto=np.clip(1-t/5,0,1)**1.5;largo=np.clip(1-t/24,0,1)**2
for vuelta in range(5):
    D=np.zeros((4,N,64,3),'f4');W=np.zeros((4,N,64,1),'f4')+1e-6
    for d in (0,1):
        p,c=PP[d];XX=lambda ids,s,g: np.where((ids<N)[:,None,None],lado(X,np.minimum(ids,N-1),s,g),col[np.maximum(ids-N,0)][:,None] if n else 0)
        for i in range(0,len(p),20000):
            q=p[i:i+20000];k=c[i:i+20000].astype('f4');a=XX(q[:,0],1+2*d,2);b=XX(q[:,1],2*d,2)
            o=abs(lado(OO,q[:,0],1+2*d,1)-lado(OO,q[:,1],2*d,1)).mean(-1);o=gaussian_filter1d(o,1.5,axis=1);w=np.repeat(np.exp(-(o/28)**2),4,1)[...,None]*k[:,None,None]
            f=(q>=N);m=~f[:,0];np.add.at(D[1+2*d],q[m,0],((b-a)*np.where(f[:,1],1,.5)[:,None,None]*w)[m]);np.add.at(W[1+2*d],q[m,0],np.repeat(k[:,None,None],64,1)[m]);m=~f[:,1];np.add.at(D[2*d],q[m,1],((a-b)*np.where(f[:,0],1,.5)[:,None,None]*w)[m]);np.add.at(W[2*d],q[m,1],np.repeat(k[:,None,None],64,1)[m])
    D/=W
    for s in range(4):
        L=gaussian_filter1d(D[s],6,axis=1,mode='nearest');H=D[s]-L;r=slice(None,None,-1) if s&1 else slice(None)
        if s<2: X+=L[:,:,None]*largo[r][None,None,:,None]+H[:,:,None]*corto[r][None,None,:,None]
        else: X+=L[:,None]*largo[r][None,:,None,None]+H[:,None]*corto[r][None,:,None,None]
    print('vuelta',vuelta,mide(X),flush=True)
A[...,:3]=X.round().clip(0,255).astype('u1');np.save(sys.argv[2]+'.npy',A);pickle.dump((K,F),open(sys.argv[2]+'.pkl','wb'))
