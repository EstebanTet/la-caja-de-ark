from ven import *
from scipy.ndimage import gaussian_filter as GF
B=np.load('fin16.npy',mmap_mode='r+');n=0;V=set()
T=np.fromfile('tiempos2.bin','<u4').reshape(-1,263)
for m in range(0x108,0x10d):
    for a,k in todo(m):
        p=np.pad(a&0xffffff,16,'edge')
        for v,i in zip(*np.unique(k,return_index=True)):
            v=int(v)
            if v in V or v not in I: continue
            y,x=divmod(int(i),k.shape[1]);o=rgb(p[y*16:y*16+48,x*16:x*16+48]).astype(float);s=o[16:32,16:32]
            az=(s[...,2]>s[...,0]+35)&(s[...,1]>s[...,0])
            if az.mean()<.08: continue
            V.add(v);q=B[I[v]][...,:3].astype(float);q=np.pad(np.pad(q,((32,32),(0,0),(0,0)),'symmetric'),((0,0),(32,32),(0,0)),'wrap')
            O=np.stack([GF(np.kron(o[...,t],np.ones((4,4))),5)[64:128,64:128] for t in range(3)],-1);L=np.stack([GF(q[...,t],5)[32:96,32:96] for t in range(3)],-1)
            M=np.clip(GF(np.pad(np.kron(az,np.ones((4,4))),16,'edge').astype(float),4)[16:80,16:80]*1.6,0,1)[...,None]
            if az.mean()>.93: O=s.mean((0,1))[None,None];L=q[32:96,32:96].mean((0,1))[None,None];M=1
            r=B[I[v]].copy();r[...,:3]=(q[32:96,32:96]+(O-L)*M).clip(0,255).round();B[I[v]]=r;n+=1
B.flush();print(n)
