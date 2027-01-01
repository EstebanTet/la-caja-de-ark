# negro.py <horno> <salida>: donde el juego no dibuja nada más que oscuridad, oscuridad y nada más
import sys,pickle,numpy as np
from scipy.ndimage import gaussian_filter,binary_opening
from mira import claves,C
K,F=pickle.load(open(sys.argv[1]+'.pkl','rb'));A=np.load(sys.argv[1]+'.npy');I={k:i for i,k in enumerate(K)};Q=pickle.load(open('mira3.pkl','rb'));ya=set();n=0
for m in C:
    w,h,_,_=C[m]
    for k in (0,1):
        if not Q[m]>>k&1: continue
        a=np.fromfile('vis/%03X.%d'%(m,k),'<u4').reshape(h*16,w*16);c=claves(a);b=a.reshape(h,16,w,16).transpose(0,2,1,3)
        for y,x in zip(*np.where(c>0)):
            i=I.get(int(c[y,x]),-1)
            if i<0 or i in ya: continue
            ya.add(i);o=np.stack([b[y,x]>>s&255 for s in (0,8,16)],-1)
            d=(o.max(-1)<44)&(b[y,x]>>24>0)
            if d.sum()<40: continue
            v,q=np.unique(b[y,x][d]&0xffffff,return_counts=True);col=int(v[q.argmax()]);e=binary_opening(np.pad((b[y,x]&0xffffff)==col,2,'edge'),np.ones((5,5),bool))
            if e[2:-2,2:-2].sum()<40: continue
            M=np.clip((gaussian_filter(np.kron(e.astype(float),np.ones((4,4))),2)[8:72,8:72]-.5)*2.5,0,1)[...,None]
            A[i,...,:3]=(A[i,...,:3]*(1-M)+np.array([col&255,col>>8&255,col>>16&255])*M).round();n+=1
# los fotogramas de lo que se mueve: lo mismo que se le ha hecho a su bloque quieto
Z=np.load('todo.npy',mmap_mode='r');f=0
for i,k in enumerate(K):
    if F[k][6]>=0 or F[k][1] not in I or k==F[k][1]: continue
    j=I[F[k][1]];t=Z[i,...,:3].astype(float);q=Z[j,...,:3].astype(float);D=A[j,...,:3]-q;S=np.clip(1.6-gaussian_filter(abs(t-q).max(-1),1)/8,0,1)[...,None]
    A[i,...,:3]=(t+D*S+gaussian_filter(D,(8,8,0),mode='nearest')*(1-S)).round().clip(0,255);f+=1
print('fotogramas',f)
print('con oscuridad',n);np.save(sys.argv[2]+'.npy',A);pickle.dump((K,F),open(sys.argv[2]+'.pkl','wb'))
