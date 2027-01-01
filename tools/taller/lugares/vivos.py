# vivos.py <horno> <salida>: lo animado: el fondo pintado, siempre el mismo, y encima solo lo que se mueve, dibujado de lo del juego en cada uno de sus dibujos
import sys
sys.argv=sys.argv[:1]+sys.argv[1:3]+['x']*2
import pickle,numpy as np
exec(open('animos.py').read().split("if __name__")[0])
from scipy.ndimage import gaussian_filter,binary_closing,binary_fill_holes,distance_transform_edt
from mira import claves
import barandas as B
BIEN={(0xF,0),(0x11,0),(0x14,0),(0x17,0),(0x47,0),(0x47,1),(0x48,0),(0x48,1),(0x49,1),(0x102,1),(0x103,1),(0x104,1),(0x108,1),(0x16F,0),(0x22A,0),(0x22A,1),(0x22E,0),(0x22E,1),(0x290,1),(0x3A9,1),(0x3AB,1)}
ARDE={0x46,0x101}|set(range(0x1D8,0x1E8))|set(range(0x41F,0x434));BASE={0xA4,0x3FA,0x3FB,0x3D8,0x3BC}
BIEN|={(m,1) for m in range(0x116,0x11A)}
TELA={(0x117,13,17),(0x118,13,17),(0x118,18,23),(0x118,21,28),(0x118,9,29)}
ch=lambda q:np.stack([q>>s&255 for s in (0,8,16)],-1).astype(np.int32)
fuego=lambda p:(p[...,0]>95)&(p[...,0]-p[...,2]>55)&(p[...,0]-p[...,1]>-5)&(p.max(-1)-p.min(-1)>60)
M0={}
def base(m,x,y,w,h):
    if m not in M0:
        try: a=B.mapa(m,'vis',0);M0[m]=(a,claves(a).reshape(C[m][1],C[m][0]))
        except Exception: M0[m]=None
    if M0[m] is None: return None
    a,c=M0[m]
    if y+h>c.shape[0] or x+w>c.shape[1]: return None
    return a[y*16:(y+h)*16,x*16:(x+w)*16]&0xffffff,c[y:y+h,x:x+w]
def rehaz(m,l,x0,y0,E):
    w=max(a for a,_,_ in E[0])+1;h=max(b for _,b,_ in E[0])+1;hay=np.zeros((h,w),bool);R=np.zeros((len(E),h*16,w*16),'u4');Pt=np.zeros((len(E),h*64,w*64,3),np.float32)
    for i,e in enumerate(E):
        for x,y,k in e: hay[y,x]=True;R[i,y*16:y*16+16,x*16:x*16+16]=P[k]&0xffffff;Pt[i,y*64:y*64+64,x*64:x*64+64]=A[I[k]][...,:3]
    H=hay.repeat(16,0).repeat(16,1);mueve=(R!=R[0]).any(0);b=base(m,x0,y0,w,h);rgb=ch(R);modo='fijo';fondo=None;fuego=(globals()['fuego'] if m in ARDE else lambda p:np.zeros(p.shape[:-1],bool))
    if b is not None and l==1 and (m in ARDE or m in BASE and not (m==0x3FB and x0==18) and not (m==0x3BC and x0!=37)):
        z,c=b;ig=((z==R[0])&H).sum()/H.sum();llama=(fuego(rgb)&mueve).any()
        if ig>.45 and not ((z!=R)&mueve).all(0)[mueve].mean()<.0:
            if all(int(c[y,x]) in I for y in range(h) for x in range(w) if hay[y,x]):
                fondo=np.zeros_like(Pt[0])
                for y in range(h):
                    for x in range(w):
                        if hay[y,x]: fondo[y*64:y*64+64,x*64:x*64+64]=A[I[int(c[y,x])]][...,:3]
                D=(R!=z)&H;modo='base'
    fx=fuego(rgb)&binary_dilation(mueve,iterations=2)
    if fondo is None:
        if fx[:,mueve].mean()>.3:      # una llama sin fondo conocido: lo pintado, quitando de alrededor lo encendido
            modo='llama';D=fx;j=binary_dilation(fx.any(0),iterations=1)
        else: D=np.broadcast_to(binary_closing(np.pad(binary_dilation(mueve,iterations=2),3),np.ones((3,3)))[3:-3,3:-3]&H,R.shape).copy()
        q=[np.corrcoef(Pt[i].mean(-1)[::4,::4][H[:,:]],rgb[i].mean(-1)[H])[0,1] for i in range(len(E))];r=int(np.nanargmax(q));fondo=Pt[r].copy()
        if modo=='llama':
            p=fondo;v=(fuego(p.astype(int))|((p.sum(-1)>560)))&binary_dilation(D.any(0),iterations=7).repeat(4,0).repeat(4,1);v=binary_dilation(v,iterations=3);vela=(rgb[0].min(-1)>140)&~D.any(0)
            i=distance_transform_edt(v,return_distances=False,return_indices=True);o=np.stack([gaussian_filter(p[i[0],i[1]][...,t],2) for t in range(3)],-1);fondo=np.where(v[...,None],o,p);D=D|(vela&binary_dilation(D.any(0),iterations=6))
    S=[];T=np.zeros((64,64))
    for i in range(len(E)):
        d=D[i]
        if modo!='fijo': d=d|(binary_closing(np.pad(d,2),np.ones((3,3)))[2:-2,2:-2]&~fx[i]&H&(d.sum()>0)&False)
        f=fx[i]&d;o=fondo.copy();pad=np.pad
        for parte in ('resto','fuego'):
            s=d&~f if parte=='resto' else f
            if not s.any(): continue
            if parte=='resto':
                c,al=B.dibuja(pad(R[i],4,mode='edge'),pad(s,4,mode='edge' if modo=='fijo' else 'constant'),T) if modo!='fijo' else B.dibuja(pad(R[i],4,mode='edge'),np.ones((h*16+8,w*16+8),bool),T)
                c,al=c[16:-16,16:-16],al[16:-16,16:-16]
                if modo=='fijo': al=np.clip(gaussian_filter(s.repeat(4,0).repeat(4,1).astype(np.float32),1.6)*2-.5,0,1)
            else:
                e=B.epx(B.epx(np.where(pad(s,4),pad(R[i],4)|1<<24,0).astype('u4')));op=(e>>24>0).astype(np.float32);g=gaussian_filter(op,1.3);c=np.stack([gaussian_filter((e>>t&255)*op,1.3) for t in (0,8,16)],-1)/np.maximum(g,1e-3)[...,None];al=np.clip((g-.42)*3.4+.4,0,1)
                luz=gaussian_filter(op,9);col=c[op>0].mean(0);luz=np.clip(luz*.75,0,.4)[...,None];o=o+(luz*col)[16:-16,16:-16]*(1-o/255);c,al=c[16:-16,16:-16]*1.05,al[16:-16,16:-16]
            o=o*(1-al[...,None])+c*al[...,None]
        S.append(o.clip(0,255))
    return modo,S
if __name__=='__main__':
    O=[t for t in objetos() if (t[0],t[1]) not in BIEN and (t[0],t[2],t[3]) not in TELA];N={};cm={}
    for m,l,x,y,E in O:
        modo,S=rehaz(m,l,x,y,E);cm[modo]=cm.get(modo,0)+1
        for e,s in zip(E,S):
            for a,b,k in e:
                if k not in N: N[k]=s[b*64:b*64+64,a*64:a*64+64].round().astype('u1')
    print(len(O),cm,len(N));A=np.load(ent+'.npy')
    for k,b in N.items(): A[I[k]][...,:3]=b
    np.save(sal+'.npy',A);pickle.dump((K,F),open(sal+'.pkl','wb'))
