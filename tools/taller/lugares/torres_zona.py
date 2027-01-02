# zona.py <grupo>: rehace los bloques de un grupo de lugares: primero lo que traen las láminas rescatadas, y el resto limpio del original
from salva import *
import sys
from collections import defaultdict
from scipy.ndimage import distance_transform_edt,convolve
from functools import lru_cache
T=np.fromfile('tiempos2.bin','<u4').reshape(-1,263);AN=defaultdict(set)
for t in T: AN[int(t[0]),int(t[1]),int(t[3]),int(t[4])].add(int(t[6]))
VIVO=set().union(*[s for s in AN.values() if len(s)>1]);COF=set(int(x) for l in open('h/cofres.mapas') for x in l.split()[1:])
S=pickle.load(open('../torre2/salva.pkl','rb'));rep,G=pickle.load(open('../torre2/grupos.pkl','rb'))
o_=lambda i:S[i][0][::4,::4].astype('u1')
def fuente(i,fuera=(),dentro=None):
    q=S[i][3].copy();n=S[i][2];H=np.ones((16,20),bool)          # por teselas de 8
    for x0,y0,x1,y1 in fuera:
        x0,y0,x1,y1=[int(v*64) for v in (x0,y0,x1,y1)];q[y0:y1,x0:x1]=n[y0:y1,x0:x1]
    if dentro:
        Z=np.zeros((512,640,1))
        for x0,y0,x1,y1 in dentro: Z[int(y0*64):int(y1*64),int(x0*64):int(x1*64)]=1
        q=q*Z+n*(1-Z)
    return o_(i),q,H
def deorig(m,x,y,w,h):
    o,c=pinta(todo(m),x,y,w,h);return o,c.astype(float),np.ones((h*2,w*2),bool)
ZON={
 't4':(list(range(0x116,0x11b)),lambda:[fuente(1)]),
 't3':(list(range(0x10f,0x115)),lambda:[fuente(0,[(0,0,4,3)])]),
 'ab':([0x190+i for i in range(0x13)]+[0x2be,0x2c7,0x2ca,0x2d2,0x2d3],lambda:[fuente(2),fuente(3,dentro=[(0,0,10,3),(4,3,6,4.5),(6,3.4,9,6),(4,6,6,8)])]),
 'se':(G[0x171],lambda:[fuente(4,[(2,2.5,3,8),(0,6,2,8)])]),
 't2':(list(range(0x108,0x10d)),lambda:[deorig(0x109,17,3,2,4)])}
def can(a): 
    u,f,i=np.unique(a.ravel(),return_index=True,return_inverse=True);return np.argsort(np.argsort(f))[i.ravel()].astype('u1').tobytes()
ent=lambda a:a[...,0].astype('u4')|a[...,1].astype('u4')<<8|a[...,2].astype('u4')<<16
GI=(lambda a:a,lambda a:a[:,::-1],lambda a:a[::-1],lambda a:a[::-1,::-1])
def tinta(x,s,d):       # lo pintado x de la tesela s, con los colores de d
    c,i=np.unique(s.ravel(),return_index=True);a=np.stack([c&255,c>>8&255,c>>16&255],-1).astype(float);e=d.ravel()[i];b=np.stack([e&255,e>>8&255,e>>16&255],-1).astype(float)
    if (a==b).all(): return x
    p=x.reshape(-1,3);g=((p[:,None]-a[None])**2).sum(2);w=1/(g+40)**2;w/=w.sum(1,keepdims=True);return (p+w@(b-a)).reshape(x.shape)
def patr(m,x0,y0,x1,y1):   # los dibujos que ya estaban mejor
    r=set()
    for a,k in todo(m):
        for y in range(y0,y1):
            for x in range(x0,x1):
                z=a[y*16:y*16+16,x*16:x*16+16]&0xffffff
                for t in GI: r.add(can(t(z)))
    return r
QUEDA={'t3':[(0x112,22,4,26,7)],'se':[(0x171,7,52,10,56),(0x171,38,16,42,20)],'ab':[(0x19d,21,7,24,10),(0x19d,19,7,21,9),(0x19e,18,5,22,8),(0x19e,25,7,27,9),(0x2d2,16,34,18,36)]}
c3=lambda z:np.stack([z&255,z>>8&255,z>>16&255],-1).astype(int)
def sigue(g,z,hit,viejo):  # True: se queda el pintado de antes
    s=c3(z);r,G_,b=s[...,0],s[...,1],s[...,2];mx=s.max(-1);mn=s.min(-1)
    if g=='t2':
        az=(b>r+35).mean();rojo=((r>140)&(G_<60)&(b<70)).mean()
        return az>.45 or (az>.08 and not hit and not ((r>35)&(G_<22)&(b<22)).any()) or (rojo>.04 and not hit)
    if g=='t3':
        return ((mx-mn<7)&(mx>58)&(mx<165)).mean()>.12 or (mn>225).mean()>.01 and not hit
    if g=='ab':
        azul=(b>100)&(b>r+50)&(G_>50)
        return azul.mean()<.03 and (((r>G_+4)&(b>G_+14)&(b<95)).mean()>.04 or navy(s).mean()>.05)
    if g=='se':
        return ((G_>r+20)|((mx<48)&(b>r+8))).mean()<.05 and ((r>G_+28)&(r>b+20)).mean()<.3
    return False
navy=lambda s:(s[...,2]>s[...,0]+30)&(s[...,1]<30)&(s[...,2]<150)
def hace(g):
    fijo=set().union(*[patr(*q) for q in QUEDA.get(g,[])]) if QUEDA.get(g) else set()
    ms,f=ZON[g];F=f();D=defaultdict(list)
    for n,(o,q,H) in enumerate(F):
        e=np.pad(ent(o),2,'edge')
        for y in range(H.shape[0]):
            for x in range(H.shape[1]):
                w=e[y*8:y*8+12,x*8:x*8+12];p=q[y*32:y*32+32,x*32:x*32+32]
                if len(np.unique(w[2:10,2:10]))<3: continue
                for t in GI: D[can(t(w)[2:10,2:10])].append((t(w),t(p)))
    ctx={};vez=defaultdict(int);cof=None
    for m in ms:
        try:L=todo(m)
        except Exception:continue
        for a,k in L:
            al=a>>24==0;r=a&0xffffff
            if al.any() and not al.all(): i=distance_transform_edt(al,return_distances=False,return_indices=True);r=r[i[0],i[1]]
            p=np.pad(r,8,'edge')
            for y in range(k.shape[0]):
                for x in range(k.shape[1]):
                    v=int(k[y,x])
                    if v and v in I:
                        c=p[y*16:y*16+32,x*16:x*16+32];h=(v,c.tobytes());vez[h]+=1
                        if v not in ctx or vez[h]>ctx[v][0]: ctx[v]=(vez[h],c)
    ks=[v for v in ctx if v not in VIVO and v not in COF and len(np.unique(ctx[v][1][8:24,8:24]))>2]
    ch=ent(o_(1))[80:96,48:64]                      # el cofre de la lámina: ya está bien como está
    ks=[v for v in ks if (ctx[v][1][8:24,8:24]==ch).mean()<.5]
    Wd=32;H_=-(-len(ks)//Wd);mo=np.zeros((H_*32,Wd*32),'u4')
    for i,v in enumerate(ks): mo[i//Wd*32:i//Wd*32+32,i%Wd*32:i%Wd*32+32]=ctx[v][1]
    if g=='ab':            # motas azul marino sueltas: el color de al lado
        nv=navy(c3(mo));dens=convolve(nv.astype(float),np.ones((5,5))/25);nv&=dens<.35
        i=distance_transform_edt(nv,return_distances=False,return_indices=True);mo=mo[i[0],i[1]]
    mr=np.stack([mo&255,mo>>8&255,mo>>16&255],-1).astype('u1');N_=nitido(suave(agr(mr,g),4),1.2,.6);R={};us=0
    for i,v in enumerate(ks):
        y,x=i//Wd*128+32,i%Wd*128+32;b=N_[y:y+64,x:x+64].copy();c=ctx[v][1];viejo=np.asarray(A[I[v]]);z=c[8:24,8:24]
        hit=0
        for j in (0,1):
            for l in (0,1):
                w=c[6+j*8:18+j*8,6+l*8:18+l*8]
                if len(np.unique(w[2:10,2:10]))<3: continue
                C_=D.get(can(w[2:10,2:10]))
                if not C_: continue
                def coste(q):
                    d=np.abs(np.stack([(q[0]>>s&255).astype(int)-(w>>s&255).astype(int) for s in (0,8,16)])).sum(0);return d[2:10,2:10].mean()*.3+(d>24).mean()*100
                q=min(C_,key=coste)
                b[j*32:j*32+32,l*32:l*32+32]=tinta(q[1],q[0][2:10,2:10],w[2:10,2:10]);us+=1;hit+=1;t=w[2:10,2:10];dif=c3(t).reshape(-1,3).mean(0)-b[j*32:j*32+32,l*32:l*32+32].reshape(-1,3).mean(0);b[j*32:j*32+32,l*32:l*32+32]+=dif*(.9 if g=='t3' else .4)
        if can(z) in fijo: continue
        if sigue(g,z,hit,viejo):
            if g=='t2':
                s=c3(z);nb=~(s[...,2]>s[...,0]+35);d=convolve(nb.astype(float),np.ones((3,3)),mode='nearest');nb&=d<5
                if nb.any() and (s[...,2]>s[...,0]+35).mean()>.6:
                    M=np.clip(GF(np.kron(nb,np.ones((4,4))),1.5)*2.5,0,1);q=viejo[...,:3].astype(float);p_=1-(M>.15);n_=np.stack([GF(q[...,t]*p_,4)/(GF(p_.astype(float),4)+1e-3) for t in range(3)],-1)
                    r=viejo.copy();r[...,:3]=(q*(1-M[...,None])+n_*.85*M[...,None]).clip(0,255);R[v]=r
            continue
        r=viejo.copy();r[...,:3]=b.clip(0,255).round();R[v]=r
    pickle.dump(R,open('../torre2/z-%s.pkl'%g,'wb'));return '%s: %d bloques de %d, %d teselas de lámina'%(g,len(R),len(ctx),us)
if __name__=='__main__':
    with Pool(4) as p:
        for s in p.imap_unordered(hace,sys.argv[1:] or list(ZON),1): print(s,flush=True)
