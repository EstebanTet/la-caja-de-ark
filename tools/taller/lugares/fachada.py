# fachada.py: la torre por fuera (0x100, 0x107, 0x10E, 0x115): sin tramado, a x4, con sus cantos y algo de piedra
import sys,numpy as np
from scipy.ndimage import gaussian_filter,median_filter
import barandas as B
def sintrama(a,op,veces=2):
    """a: color h w 3, op: lo que hay. El tramado de ajedrez y de rayas, a su tono medio."""
    a=a.astype(np.float32)
    for _ in range(veces):
        p=np.pad(a,((1,1),(1,1),(0,0)),'edge');c=p[1:-1,1:-1];n,s,o,e=p[:-2,1:-1],p[2:,1:-1],p[1:-1,:-2],p[1:-1,2:];d=[p[:-2,:-2],p[:-2,2:],p[2:,:-2],p[2:,2:]]
        f=lambda x,y:np.abs(x-y).sum(-1)
        cruz=(f(n,c)>12).astype(int)+(f(s,c)>12)+(f(o,c)>12)+(f(e,c)>12);dd=sum((f(q,c)<30).astype(int) for q in d)
        m=(n+s+o+e)/4;par=np.maximum.reduce([f(n,m),f(s,m),f(o,m),f(e,m)])
        t=(cruz>=3)&(dd>=2)&(par<95)&(f(c,m)<200)&op
        # y junto a uno de ellos
        k=t[...,None];a=np.where(k,(c*.5+m*.5),c)
    return a
def grande(a,op,tex=None,fuerza=1.):
    """-> color x4 y cuanto"""
    s=sintrama(a,op);q=(s.clip(0,251)/4).round()*4;cod=(q[...,0].astype('u4')|q[...,1].astype('u4')<<8|q[...,2].astype('u4')<<16)|1<<24;cod=np.where(op,cod,0).astype('u4')
    e=B.epx(B.epx(cod));o=(e>>24>0).astype(np.float32);col=np.stack([e>>t&255 for t in (0,8,16)],-1)*o[...,None]
    G=lambda f,s:gaussian_filter(f.astype(np.float32),s);w=np.maximum(G(o,1.25),1e-3);c=np.stack([G(col[...,t],1.25) for t in range(3)],-1)/w[...,None];al=np.clip((w-.5)*3.2+.5,0,1)
    for sg,k in ((1.6,.9),(4.,.35)):
        v=np.maximum(G(o,sg),1e-3);b=np.stack([G(c[...,t]*o,sg) for t in range(3)],-1)/v[...,None];c=c+np.clip(c-b,-38,38)*k*fuerza
    L=c.mean(-1);gx=G(L,.7);dx=np.hypot(np.gradient(gx,axis=0),np.gradient(gx,axis=1));osc=np.clip((dx-7)/16,0,1)*np.clip((95-gx)/70,0,1);c=c*(1-.45*osc[...,None])
    if tex is not None: c=c*(1+tex[...,None])
    return c.clip(0,255),al
def piedra(h,w,semilla=3):
    r=np.random.RandomState(semilla);n=lambda s:(lambda g:g/g.std())(gaussian_filter(r.randn(h,w),s,mode='wrap'));t=n(.8)*.022+n(2.2)*.022+n((1.2,4))*.018
    g=n(3.);grieta=np.abs(g)<.035;return t-.13*gaussian_filter((grieta&(n(14)>.7)).astype(np.float32),.6)
if __name__=='__main__':   # fachada.py <horno> <salida>
    import pickle
    from mira import claves
    ent,sal=sys.argv[1:3];K,F=pickle.load(open(ent+'.pkl','rb'));A=np.load(ent+'.npy');I={k:i for i,k in enumerate(K)};N={}
    a=np.fromfile('vis/100.0','<u4').reshape(1024,512);op=a>>24>0;rgb=np.stack([a>>s&255 for s in (0,8,16)],-1);c,al=grande(rgb,op,piedra(4096,2048));o=np.dstack([c,al*255]).round().astype('u1');q=claves(a)
    for y in range(64):
        for x in range(32):
            k=int(q[y,x])
            if k and k not in I and k not in N and op[y*16:y*16+16,x*16:x*16+16].any(): N[k]=o[y*64:y*64+64,x*64:x*64+64];F[k]=(k,0,0x100,0,x,y,0.,0,-2)
    A=np.concatenate([A,np.stack(list(N.values()))]);K+=list(N);np.save(sal+'.npy',A);pickle.dump((K,F),open(sal+'.pkl','wb'));print('fachada',len(N))
