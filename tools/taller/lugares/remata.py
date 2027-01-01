# junta lo horneado, pinta lo que falta y hace transparentes los huecos
import sys,struct,numpy as np,time,pickle
from multiprocessing import Pool
from scipy.ndimage import distance_transform_edt,gaussian_filter,binary_dilation,zoom
from pinta import *
FI='<IIiiiifII'
def rgb(a): return np.stack([a>>s&255 for s in (0,8,16)],-1).astype('u1')
def lee(nombres):
    B={}
    for f in nombres:
        b=open(f,'rb').read();p=0
        while p<len(b):
            t=struct.unpack_from(FI,b,p);n,=struct.unpack_from('<i',b,p+36);p+=40
            k=t[0]
            if k not in B or B[k][0][6]<t[6]:
                B[k]=(t,np.frombuffer(b,'<u4',4096,p).reshape(64,64),np.frombuffer(b,'<u4',n,p+16384).reshape(-1,48,48) if n else None)
            p+=16384+n*4
    return B
def llena(c):   # los huecos, con el color de al lado
    h=c>>24==0;r=rgb(c)
    if h.any() and not h.all():
        i=distance_transform_edt(h,return_distances=False,return_indices=True);r=r[i[0],i[1]]
    return r,h
def grande(m,s): return gaussian_filter(np.kron(m.astype(float),np.ones((4,4))),s)
def lote(a):
    m,L_=a;import ctypes
    R={};o=rgb(np.fromfile('vis/%03X.0'%m,'<u4'))[None];P=None
    for k,(t,px,ctx) in L_:
        r=rgb(px).astype(float);al=np.full((64,64),255,'u1')
        if t[7]:
            if P is None:
                cs=np.concatenate([rgb(x[1][2][0]).reshape(1,-1,3) for x in L_ if x[1][0][7]],1);P=Pinta(parecidas(cs,12,'%03X'%m),150000)
            c,h=llena(ctx[0]);z,_=P.zona(c,16,16,16,16)
            if t[6]<0:
                f=np.zeros((48,48),bool);f[:]=(ctx[0]&0xffffff)!=(ctx[1]&0xffffff);M=np.clip(grande(binary_dilation(f),2)*1.6,0,1)[64:128,64:128]
            else:
                f=np.zeros((16,16));
                for q in range(4):
                    if t[7]>>q&1: f[(q>>1)*8:(q>>1)*8+8,(q&1)*8:(q&1)*8+8]=1
                M=np.clip(gaussian_filter(np.pad(np.kron(f,np.ones((4,4))),8,'edge'),1.5)[8:72,8:72]*1.5,0,1)
            r=(r,z.astype(float),M) if t[6]<0 else r*(1-M[...,None])+z*M[...,None]
        if ctx is not None:
            h=ctx[0]>>24==0
            if h.any(): al=(255-np.clip((grande(h,3)[64:128,64:128]-.5)*3+.5,0,1)*255).round().astype('u1')
        R[k]=(r if isinstance(r,tuple) else r.round().clip(0,255).astype('u1'),al)
    return R
if __name__=='__main__':
    t0=time.time();B=lee(sys.argv[2:]);print(len(B),'bloques',time.time()-t0,flush=True);paletas()
    G={}
    for k,v in B.items():
        if v[2] is not None: G.setdefault(v[0][2],[]).append((k,v))
    F={k:(rgb(v[1]),None) for k,v in B.items() if v[2] is None}
    with Pool(4) as p:
        for n,R in enumerate(p.imap_unordered(lote,sorted(G.items(),key=lambda e:-len(e[1])),1)):
            F.update(R)
            if n%100==0: print(n,'de',len(G),'%.0f s'%(time.time()-t0),flush=True)
    for k,(r,al) in list(F.items()):
        if isinstance(r,tuple):
            _,z,M=r;b=B[k][0][1];q=F.get(b);q=q[0] if q and not isinstance(q[0],tuple) else z;F[k]=((q*(1-M[...,None])+z*M[...,None]).round().clip(0,255).astype('u1'),al)
    K=list(F);A=np.zeros((len(K),64,64,4),'u1')
    for i,k in enumerate(K): A[i,...,:3]=F[k][0];A[i,...,3]=255 if F[k][1] is None else F[k][1]
    np.save(sys.argv[1]+'.npy',A);pickle.dump((K,{k:B[k][0] for k in K}),open(sys.argv[1]+'.pkl','wb'));print('hecho %.0f s'%(time.time()-t0))
