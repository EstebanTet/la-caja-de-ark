# El cofre abierto, con las piezas del cerrado que está pintado. abre(cerrado 64x64x3) -> 64x64x3
import numpy as np
from PIL import Image,ImageFilter
def estira(a,h): return np.asarray(Image.fromarray(a.round().clip(0,255).astype('u1')).resize((a.shape[1],h),Image.LANCZOS)).astype(float)
def abre(c):
    c=c.astype(float);liso=c.copy();t=np.linspace(0,1,22)[None,:,None]   # sin cerradura
    liso[:,21:43]=c[:,19:21].mean(1,keepdims=True)*(1-t)+c[:,44:46].mean(1,keepdims=True)*t
    o=c.copy()
    # la tapa, levantada: se ve más corta, y por dentro del canto queda en sombra
    tapa=estira(liso[2:36],20);tapa*=np.linspace(1.04,.72,20)[:,None,None];o[2:22]=tapa
    canto=estira(liso[37:45],6);o[22:28]=canto
    y,x=np.mgrid[28:41,3:61];f=np.clip((y-28)/13,0,1)[...,None]   # el hueco
    d=np.clip(np.minimum(x-3,60-x)/7,0,1)[...,None];o[28:41,3:61]=(np.array([14,7,9])*(1-f)+np.array([44,20,18])*f)*(.45+.55*d)
    o[28:30,3:61]*=.5
    o[28:41,:3]=c[28:41,:3];o[28:41,61:]=c[28:41,61:]
    # la caja, con su borde dorado arriba y la cerradura a la vista
    caja=estira(c[38:63],22);o[41:63]=caja
    rim=estira(liso[38:43],3)*1.05;o[40:43]=rim
    o[39,3:61]*=.3
    # el pasador, colgando de la tapa
    p=estira(c[28:39,24:40],9);o[19:28,24:40]=p*.92
    return o.clip(0,255).round().astype('u1')
if __name__=='__main__':   # cofre_abierto.py <horno> <salida>: y los deja en h/*.mapas, para que cada lugar los lleve
    import pickle,sys
    K,F=pickle.load(open(sys.argv[1]+'.pkl','rb'));A=np.load(sys.argv[1]+'.npy');I={k:i for i,k in enumerate(K)}
    L=[l.split() for l in open('cofres.txt')];P=lambda v:np.array(v,'u8').astype('<u4').reshape(16,16);rgb=lambda a:np.stack([a>>s&255 for s in (0,8,16)],-1).astype(float)
    D={};M={}
    for p in L: D.setdefault((int(p[2]),int(p[3])),(P(p[4:260]),P(p[260:])));M.setdefault(int(p[0],16),set()).add(int(p[3]))
    a0,b0=(int(x) for x in L[0][2:4]);normal=D[a0,b0][1]&0xffffff;bien=abre(A[I[a0]][...,:3]);cofre=[k for k in D if k[0]==a0];nuevos=[];S=[]
    for (a,b),(s,o) in D.items():
        if a==b or not b or (b in I and (a,b)!=(a0,b0) and F[b][6]>=0): S.append(None);continue   # ya pintado
        s,o=s&0xffffff,o&0xffffff;z=np.asarray(Image.fromarray(rgb(o).astype('u1')).resize((64,64),Image.BICUBIC)).astype(float)
        # si hay otro abierto pintado con el mismo dibujo y otros colores, ese
        for (_,q),(_,r) in D.items():
            if q!=b and q in I and q!=b0:
                u,v=rgb(r&0xffffff),rgb(o);c=np.corrcoef(u.sum(-1).ravel(),v.sum(-1).ravel())[0,1] if u.std()>1 and v.std()>1 else 0
                if c>.9: z=(A[I[q]][...,:3].astype(float)*(v.mean((0,1))/np.maximum(u.mean((0,1)),1))).clip(0,255)
        g=lambda m:np.asarray(Image.fromarray((m*255).astype('u1')).resize((64,64),Image.BICUBIC).filter(ImageFilter.GaussianBlur(.7))).astype(float)[...,None]/255
        if a in I: m=g(s==o);z=z*(1-m)+A[I[a]][...,:3]*m
        m=g((o==normal)&(s!=o));z=z*(1-m)+bien*m
        if b==b0: z=bien.astype(float)
        nuevos.append((b,np.dstack([z.clip(0,255).round().astype('u1'),np.full((64,64),255,'u1')])));S.append(z)
    T=[np.hstack([np.dstack([A[I[k[0]]][...,:3]]) if k[0] in I else np.zeros((64,64,3)),np.asarray(Image.fromarray(rgb(D[k][1]).astype('u1')).resize((64,64),0)),S[n] if S[n] is not None else A[I[k[1]]][...,:3] if k[1] in I else np.zeros((64,64,3))]) for n,k in enumerate(D)]
    while len(T)%6: T.append(T[0]*0)
    Image.fromarray(np.vstack([np.hstack(T[i:i+6]) for i in range(0,len(T),6)]).astype('u1')).save('q9.png')
    ya=[x for x in nuevos if x[0] in I];mas=[x for x in nuevos if x[0] not in I]
    for k,z in ya: A[I[k]]=z
    if mas: A=np.concatenate([A,np.stack([z for _,z in mas])]);K=K+[k for k,_ in mas];F.update({k:(k,0,0,0,0,0,1.,0,0) for k,_ in mas})
    hay=set(K);ex=open('h/cofres.mapas','w')
    for m,s in M.items(): ex.write('%x %s\n'%(m,' '.join(str(x) for x in s if x in hay)))
    print('abiertos',len(nuevos),'de',len(D),'nuevos',len(mas));np.save(sys.argv[2]+'.npy',A);pickle.dump((K,F),open(sys.argv[2]+'.pkl','wb'))
