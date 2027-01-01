# llamas.py <horno> <salida>: las llamas enteras de una vez, sin la raya de entre dos bloques: el fondo pintado sin ellas, la llama del juego suavizada y su luz
import sys;sys.argv=['x']+sys.argv[1:3]
exec(open('fuegos.py').read().split("if __name__=='__main__'")[0])
from scipy.ndimage import gaussian_filter as G,binary_fill_holes,distance_transform_edt
import barandas as B
VISTO=[];SOLO={0x101,0x102,0x103,0x104}
BIEN=(0x117,9,29),(0x117,13,29);MAL=(0x116,15,37),(0x116,21,37),(0x117,31,17),(0x118,23,17),(0x119,21,17)
REAL={}
for g in range(4):
    for m,v in pickle.load(open('reloj%d.pkl'%g,'rb')).items():
        if m in range(0x101,0x11A): REAL[m]=v
NUEVAS=set()
for m,(S_,bl) in REAL.items():
    for h,z in bl.items():
        if h in I and h not in P: P[h]=z;NUEVAS.add(h)
def grupos(m):
    S_,bl=REAL[m];g=(S_!=S_[0]).any(0);L,n=label(g)
    for i in range(1,n+1):
        ys,xs=np.where(L==i);x0,y0=xs.min(),ys.min();E=[]
        for k in S_:
            e=tuple((int(x-x0),int(y-y0),int(k[y,x])) for x,y in zip(xs,ys))
            if e not in E: E.append(e)
        if all(h in I and h in P for e in E for *_,h in e): yield (m,1,int(x0),int(y0),E),1.
up=lambda a:a.repeat(4,0).repeat(4,1)
def pinta(E):
    w=max(a for a,_,_ in E[0])+1;h=max(b for _,b,_ in E[0])+1;R=np.stack([raw(e,w,h) for e in E]);hay=np.zeros((h,w),bool);Pt=np.zeros((len(E),h*64,w*64,3),np.float32)
    for i,e in enumerate(E):
        for x,y,k in e: hay[y,x]=1;Pt[i,y*64:y*64+64,x*64:x*64+64]=A[I[k]][...,:3]
    H=hay.repeat(16,0).repeat(16,1);mv=(R!=R[0]).any(0);f=np.stack([binary_fill_holes(a) for a in fu(ch(R))&binary_dilation(mv)])
    # el fondo: de cada punto, el dibujo en que no arde ni de cerca; donde arde siempre, lo de alrededor
    cerca=np.stack([up(binary_dilation(a,iterations=2)) for a in f]);r=np.stack([distance_transform_edt(~up(a)) for a in f]).argmax(0)
    o=np.take_along_axis(Pt,r[None,...,None],0)[0];v=cerca.all(0);i=distance_transform_edt(v|~up(H),return_distances=False,return_indices=True)
    o=np.where(v[...,None],np.stack([G(o[i[0],i[1]][...,t],3) for t in range(3)],-1),o)
    for e in E:
        for x,y,k in e: Fondo[k]=o[y*64:y*64+64,x*64:x*64+64]
    return [enciende(o,a,b) for a,b in zip(f,R)]
Fondo={};BB=slice(16,-16)
def enciende(o,f,R):
        e=B.epx(B.epx(np.pad(np.where(f,R|1<<24,0),4).astype('u4')));op=(e>>24>0).astype(np.float32);g=G(op,1.5)
        c=np.stack([G((e>>t&255)*op,1.5) for t in (0,8,16)],-1)/np.maximum(g,1e-3)[...,None];al=np.clip((g-.42)*3.4+.4,0,1)
        luz=np.clip(G(op,9)*.75,0,.4)[...,None];col=c[op>0].mean(0) if op.any() else 0;p=o+(luz*col)[BB,BB]*(1-o/255);return (p*(1-al[BB,BB][...,None])+c[BB,BB]*1.05*al[BB,BB][...,None]).clip(0,255)
def casan(N,pares):
    # un bloque sirve a varias llamas: en la raya, todos ceden hacia el mismo color
    for _ in range(3):
        d={}
        for a,b in pares:
            m=(N[a][:,-1]+N[b][:,0])/2;d.setdefault((a,1),[]).append(m);d.setdefault((b,0),[]).append(m)
        for (k,lado),v in d.items():
            r=np.clip(1-np.arange(64)/6,0,1)[None,:,None]
            if lado: N[k]+=(np.mean(v,0)-N[k][:,-1])[:,None]*r[:,::-1]
            else: N[k]+=(np.mean(v,0)-N[k][:,0])[:,None]*r
if __name__=='__main__':
    U={};pares=set()
    for (m,l,x,y,E),fr in [t for m in sorted(SOLO) for t in grupos(m)]+O:
        if m not in SOLO or l!=1: continue
        for e,s in zip(E,pinta(E)):
            q={(a,b):k for a,b,k in e}
            for (a,b),k in q.items():
                U.setdefault(k,[]).append(s[b*64:b*64+64,a*64:a*64+64])
                if (a+1,b) in q: pares.add((k,q[a+1,b]))
    N={k:np.mean(v,0) for k,v in U.items()};casan(N,pares)
    # las cortinas del viento, con la misma raya
    U={};q2=set()
    for m in (0x117,0x118,0x119):
        for (_,_,x,y,E),_ in grupos(m):
            for e in E:
                q={(a,b):k for a,b,k in e if k not in N and fu(ch(P[k])).sum()<90 and (ch(P[k]).sum(-1)>330).sum()>50}
                for (a,b),k in q.items():
                    U[k]=A[I[k]][...,:3].astype(np.float32)
                    if (a+1,b) in q: q2.add((k,q[a+1,b]))
    q2={p for p in q2 if np.abs(ch(P[p[0]])[:,-1]-ch(P[p[1]])[:,0]).sum(-1).mean()<60};casan(U,q2);N.update({k:U[k] for p in q2 for k in p});print('cortinas',len(q2))
    # los braseros: el fuego y el cuenco bien pintados, en los otros sitios donde el juego tiene los mismos puntos
    OB={(t[0],t[2],t[3]):t[4] for t,_ in O};D=[k for b in BIEN for e in OB[b] for *_,k in e]
    for t in MAL:
        quieto={}
        for e in OB[t]:
            for a,b,k in e: quieto.setdefault((a,b),[]).append(A[I[k]][...,:3])
        for e in OB[t]:
            for a,b,k in e:
                if k in N or fu(ch(P[k])).sum()<4: continue
                ar=fu(ch(P[k]));q=[((P[k]==P[j]).sum() if (P[k]==P[j])[ar].all() and (fu(ch(P[j]))==ar).all() else 0) for j in D];j=D[int(np.argmax(q))];ig=P[k]==P[j]
                if max(q)<40: print('sin par',hex(t[0]),t[1:],max(q));continue
                ig=np.pad(ig,4,mode='edge');L,n=label(ig);z=np.bincount(L.ravel());ig=ig&(z[L]>=6);ig=binary_fill_holes(ig|np.pad(binary_dilation(ar,iterations=3),4,mode='edge'));w=np.clip(G(ig.repeat(4,0).repeat(4,1).astype(np.float32),3)*2.4-.5,0,1)[16:-16,16:-16,None]
                N[k]=A[I[j]][...,:3]*w+np.median(quieto[a,b],0)*(1-w)
    # las del fondo de delante: alrededor no hay nada, solo la llama y su luz
    T={}
    for (m,l,x,y,E),fr in O:
        if m<0x1D8 or m in (0x22A,0x1F4) or fr<.9: continue
        if l==1 and m!=0x427: continue
        w=max(a for a,_,_ in E[0])+1;h=max(b for _,b,_ in E[0])+1;R=np.stack([raw(e,w,h) for e in E]);hay=np.zeros((h*16,w*16),bool)
        for a,b,_ in E[0]: hay[b*16:b*16+16,a*16:a*16+16]=1
        mv=(R!=R[0]).any(0);f=fu(ch(R))&binary_dilation(mv)
        if l==0: v=np.unique(R[:,mv&hay][~f[:,mv&hay]],return_counts=True);nada=v[0][v[1].argmax()]
        for e,r,g in zip(E,R,f):
            col=np.zeros((h*64,w*64,4),np.float32)
            for a,b,k in e: col[b*64:b*64+64,a*64:a*64+64]=A[I[k]]
            if l==0:
                hueco=up(binary_dilation((r==nada)|g));q=B.epx(B.epx(np.pad(np.where(g,r|1<<24,0),4).astype('u4')));op=(q>>24>0).astype(np.float32);z=G(op,1.5);s=slice(16,-16)
                c=np.stack([G((q>>t&255)*op,1.5) for t in (0,8,16)],-1)/np.maximum(z,1e-3)[...,None];al=np.clip((z-.42)*3.4+.4,0,1)[s,s];luz=np.clip(G(op,7)*.9,0,.4)[s,s];med=c[op>0].mean(0);a2=1-(1-al)*(1-luz)
                n=np.concatenate([(c[s,s]*al[...,None]+med*(luz*(1-al))[...,None])/np.maximum(a2,1e-3)[...,None],a2[...,None]*255],-1)
                solido=G(up((r!=nada)&~g).astype(np.float32),1.5)[...,None];solido=np.clip(solido*2-.5,0,1);n[...,3:]=np.maximum(n[...,3:],solido*255);n[...,:3]=n[...,:3]*(1-solido)+col[...,:3]*solido;col=np.where(hueco[...,None]&hay.repeat(4,0).repeat(4,1)[...,None],n,col)
            else:
                mal=(col[...,:3].sum(-1)>430)&up(ch(r).sum(-1)<330)&~up(g)
                if mal.sum()<20: continue
                mal=binary_dilation(mal,iterations=8)&(col[...,0]-col[...,2]<70);mal[h*32:]=0
                col=np.where(mal[...,None],np.roll(col,-32,1),col);print('mancha',hex(m),x,y)
            for a,b,k in e: T[k]=col[b*64:b*64+64,a*64:a*64+64]
    print(len(N),len(T));A2=np.load(ent+'.npy')
    for k,b in N.items(): A2[I[k]][...,:3]=b.round().clip(0,255).astype('u1')
    for k,b in T.items(): A2[I[k]]=b.round().clip(0,255).astype('u1')
    np.save(sal+'.npy',A2);pickle.dump((K,F),open(sal+'.pkl','wb'))
    V=[(h,m) for m in sorted(REAL) for h in REAL[m][1] if h in NUEVAS];V=list(dict.fromkeys(V));R=Image.new('RGB',(1600,1100));print('nuevas',len(V))
    for n,(h,m) in enumerate(V[:88]):
        R.paste(Image.fromarray(ch(P[h]&0xffffff).astype('u1')).resize((64,64),0),(n%11*145,n//11*135+12));R.paste(Image.fromarray(np.asarray(A2[I[h]][...,:3])),(n%11*145+66,n//11*135+12));ImageDraw.Draw(R).text((n%11*145,n//11*135),hex(m))
    R.save('q.png')
