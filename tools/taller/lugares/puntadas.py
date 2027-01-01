# puntadas.py: rayitas blancas sueltas de las láminas, que el juego no tiene en ese sitio
import numpy as np,pickle
from scipy.ndimage import maximum_filter,uniform_filter
from mira import claves,C
K,F=pickle.load(open('fin4.pkl','rb'));I={k:i for i,k in enumerate(K)}
def puntos():
    P={}
    for m in sorted(C):
        w,h,_,_=C[m]
        for k in (0,1):
            try:a=np.fromfile('vis/%03X.%d'%(m,k),'<u4').reshape(h*16,w*16)
            except Exception: continue
            u,i=np.unique(claves(a),return_index=True);a=np.pad(a,2,'edge')
            for z,j in zip(u.tolist(),i.tolist()):
                if z in I and z not in P: y,x=divmod(j,w);P[z]=(m,a[y*16:y*16+20,x*16:x*16+20].copy())
    return P
def lum(c): return c[...,0]*.3+c[...,1]*.59+c[...,2]*.11
def quita(b,o):   # b 64x64x4; o 20x20
    p=np.stack([o>>s&255 for s in (0,8,16)],-1).astype(np.float32);top=maximum_filter(lum(p),3)[2:-2,2:-2]
    top=top.repeat(4,0).repeat(4,1);top=uniform_filter(top,5,mode='nearest')
    c=b[...,:3].astype(np.float32);L=lum(c);tope=top*1.1+14;sobra=L-tope;blanco=L-uniform_filter(L,13,mode='nearest')
    k=(sobra>26)&(blanco>30);return k,c,L,tope
if __name__=='__main__':
    import time;t=time.time();A=np.load('fin4.npy',mmap_mode='r');P=puntos();print(time.time()-t)
    pickle.dump(P,open('puntos.pkl','wb'));print(len(P))
    N=[]
    for z,(m,o) in P.items():
        k,*_=quita(A[I[z]],o);n=int(k.sum())
        if n>=12: N.append((n,z,m))
    import collections
    print(len(N),collections.Counter('%X'%m for n,z,m in N).most_common(25));pickle.dump(N,open('punt.pkl','wb'))
    from PIL import Image
    N.sort();R=Image.new('RGB',(16*100,8*200));pick=N[::max(1,len(N)//64)][:64]
    for j,(n,z,m) in enumerate(pick):
        x,y=j%16*100,j//16*200;o=P[z][1][2:-2,2:-2];R.paste(Image.fromarray(np.array(A[I[z]][...,:3])).resize((96,96)),(x,y));R.paste(Image.fromarray(np.stack([o>>s&255 for s in (0,8,16)],-1).astype('u1')).resize((96,96),0),(x,y+98))
    R.save('q.png')
