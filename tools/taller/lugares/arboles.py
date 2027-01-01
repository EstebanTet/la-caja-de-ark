# arboles.py <horno> <salida> <lámina>: los árboles del pueblo enteros, sacados de una sola vez de la lámina pintada, con el canto de hojas y la hierba detrás
import sys,pickle,numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter as G,binary_opening,binary_erosion,binary_dilation,distance_transform_edt as D
from mira import claves,C
from copa import copa as redonda
LAMINA=sys.argv[3]
K,F=pickle.load(open(sys.argv[1]+'.pkl','rb'));I={k:i for i,k in enumerate(K)};A=np.load(sys.argv[1]+'.npy')
M=0xA;mw,mh=C[M][:2];a=np.fromfile('visn/%03X.0'%M,'<u4').reshape(mh*16,mw*16);k=claves(a);rng=np.random.default_rng(7)
k=np.array([[int(v) for v in r] for r in k],dtype=object)
u_,n_=np.unique(k.ravel().astype('u8'),return_counts=True);n_[u_==0]=0;PRADO=int(u_[n_.argmax()]);HIERBA=A[I[PRADO]][...,:3].astype(np.float32)
# --- el árbol: 3x6 bloques desde una fila por encima de los hombros ---
def arbol(x,y):
    im=np.asarray(Image.open(LAMINA).convert('RGB')).astype(np.float32);s=im[(y-1)*64:(y+5)*64,x*64:(x+3)*64].copy();h,w=s.shape[:2]
    # el hueco oscuro del centro: hojas de al lado
    yy,xx=np.mgrid[:h,:w]
    def tapa(cx,cy,rx,ry,dx,dy):
        m=np.clip(1.6-np.hypot((xx-cx)/rx,(yy-cy)/ry)*1.25,0,1)[...,None];o=np.roll(s,(dy,dx),(0,1));g=np.stack([G(s[...,t],14)-G(o[...,t],14) for t in range(3)],-1)*.6
        s[:]=s*(1-m)+np.clip(o+g,0,255)*m
    return s,tapa
def copa():
    z=np.zeros((12,6),bool);z[1,2:4]=z[2:4,1:5]=z[4:7]=z[7,1:5]=1;b=z.repeat(32,0).repeat(32,1)
    yy,xx=np.mgrid[-26:27,-26:27];r=binary_erosion(np.pad(b,40),iterations=5);r=binary_opening(r,(xx**2+yy**2)<=22**2);r=G(r.astype(np.float32),5)>.5
    d=D(r)-D(~r);o=r.copy();ys,xs=np.where((d>-.5)&(d<1.5));n=len(ys)
    for j in rng.permutation(n)[:n//4]:
        R=rng.uniform(5,9);e=rng.uniform(.6,1);t=rng.uniform(0,np.pi);y0,x0=ys[j],xs[j];Y,X=np.mgrid[y0-9:y0+10,x0-9:x0+10];u=(X-x0)*np.cos(t)+(Y-y0)*np.sin(t);v=-(X-x0)*np.sin(t)+(Y-y0)*np.cos(t)
        o[Y,X]|=(u/R)**2+(v/(R*e))**2<=1
    o=o[40:-40,40:-40]&b
    return o,b
def monta(x,y,huecos):
    s,t=arbol(x,y)
    for h in huecos: t(*h)
    # arriba, el lado que no tapa nadie de otro árbol igual, y su espejo
    q,t2=arbol(10,23);q[:,:96]=q[:,191:95:-1]
    yy,xx=np.mgrid[:s.shape[0],:s.shape[1]];z=np.clip(2.2-np.hypot((xx-96)/42,(yy-150)/52)*1.9,0,1)[...,None];q=q*(1-z)+s*z;v=np.clip((yy-176)/24,0,1)[...,None];s=q*(1-v)+s*v;e=s
    verde=binary_opening((s[...,1]>s[...,0]*.97)&(s[...,1]>70),iterations=1)
    bajo=(yy>7*32-4);tr=(abs(xx-96)<36)
    m,b=copa();m&=~verde;m=binary_opening(m,iterations=2);d=D(m);al=np.clip(G(m.astype(np.float32),.8)*1.15,0,1);canto=np.clip((3.2-d)/2.2,0,1)*(m)
    canto[bajo&tr]=0;e[bajo&tr]=s[bajo&tr]
    c=e*(1-canto[...,None]*.62)+np.array([48,24,10],np.float32)*(canto[...,None]*.62)
    # el tronco y la hierba pisada: de la lámina tal cual, fundidos con lo de al lado
    g=np.zeros(m.shape,np.float32);g[7*32+8:11*32,1*32-20:5*32+20]=1;g[10*32:,:]*=1;g=np.clip(G(g,9)*1.6-.3,0,1);g[:7*32]=0;g[-3:]=0
    resto=(yy>7*32-10)&(yy<8*32+8)&(abs(xx-96)>33+(yy>244)*6);w=np.clip(G(binary_dilation(resto,iterations=3).astype(np.float32),2)*1.3,0,1)[...,None];s=s*(1-w)+np.roll(s,-34,0)*w
    return c,al,s,g
if __name__=='__main__':
    c,al,s,g=monta(4,25,[(96,150,26,30,-52,16),(96,150,20,24,50,40),(96,166,52,13,0,38),(96,186,16,14,-40,10)])
    # la copa de la lámina sale con los hombros cuadrados de la consola: en su lugar, una redonda pintada hoja a hoja
    c,al=redonda(6);yy=np.arange(384)[:,None]
    cu=al>.5;so=np.clip(G(np.roll(cu,16,0).astype(np.float32),7),0,1)*(yy>200)*.55  # lo que la copa oscurece en el tronco
    s=s*(1-so[...,None])+np.array([38,30,16],np.float32)*so[...,None]
    # dónde hay árboles: por sus bloques de siempre
    from collections import Counter
    N=lambda y,x:int(k[y,x]) if 0<=y<mh and 0<=x<mw else None
    top=N(28,19);P=[(int(x)-1,int(y)) for y,x in zip(*np.where(k==top))]
    rel={}
    for x,y in P:
        for j in range(-1,4):
            for i in range(3):
                v=N(y+j,x+i)
                if v and v!=PRADO: rel.setdefault(v,Counter())[(i,j)]+=1
    V=Counter()
    for y in range(mh):
        for x in range(mw):
            r=rel.get(N(y,x))
            if r and len(r)==1: (i,j),=r;V[(x-i,y-j)]+=1
    mas=[p for p,n in V.items() if p not in P and (n>=3 or (p[0] in(-2,-1,62,63) or p[1]<1) and n>=2)];P+=mas;print(len(P),'de ellos sin copa entera',mas)
    c=c.astype(np.float32);G0=np.zeros((mh*64,mw*64,3),np.float32)
    for y in range(mh):
        for x in range(mw):
            v=N(y,x)
            if v: b=A[I[v]].astype(np.float32);t=b[...,3:]/255;G0[y*64:y*64+64,x*64:x*64+64]=b[...,:3]*t+HIERBA*(1-t)
            else: G0[y*64:y*64+64,x*64:x*64+64]=HIERBA
    vale=np.ones(G0.shape[:2],bool);toca={}
    def sitio(x,y):
        Y,X=(y-1)*64,x*64;y0,x0=max(0,-Y),max(0,-X);y1,x1=min(384,G0.shape[0]-Y),min(192,G0.shape[1]-X)
        return (slice(Y+y0,Y+y1),slice(X+x0,X+x1)),(slice(y0,y1),slice(x0,x1))
    b0=copa()[1]
    lejos=vale.copy()
    for x,y in P: m_,l_=sitio(x,y);vale[m_]&=~b0[l_];z=b0[l_].copy();z[max(0,(7*32-l_[0].start)):]=1;lejos[m_]&=~z
    # lo que tapaban las copas: hierba con el tono de lo de alrededor
    R=np.tile(HIERBA,(mh,mw,1));w=G(lejos.astype(np.float32),30);T=np.stack([G((G0[...,t]-R[...,t])*lejos,30)/(w+.15) for t in range(3)],-1)
    T=T.mean(-1,keepdims=True).clip(-22,8)*np.array([1,1,.8],np.float32)
    Y=np.where(vale[...,None],G0,R+T);lis=G(vale.astype(np.float32),5)[...,None]*vale[...,None];Y=G0*lis+(R+T)*(1-lis)*vale[...,None]+Y*(~vale)[...,None]
    for x,y in sorted(P,key=lambda p:p[1]):
        m_,l_=sitio(x,y);t=Y[m_];gg=g[l_][...,None];aa=al[l_][...,None];t=t*(1-gg)+s[l_]*gg;Y[m_]=t*(1-aa)+c[l_]*aa
    cel={}
    for x,y in P:
        for j in range(-1,5):
            for i in range(3):
                v=N(y+j,x+i)
                if v: cel.setdefault(v,set()).add((x+i,y+j))
    B=A.copy();mal=[]
    for v,S in cel.items():
        todos=[(int(x),int(y)) for y,x in zip(*np.where(k==v))]
        if v==PRADO: continue
        S=[q for q in todos if q in S];z=np.stack([Y[y*64:y*64+64,x*64:x*64+64] for x,y in S[:40]])
        e=abs(z-np.median(z,0)).mean((1,2,3));d=float(e.max());e=z[e.argmin()]
        if len(S)<len(todos)*.5: mal.append((hex(v)[-6:],len(S),len(todos)));continue
        if d>14: mal.append((hex(v)[-6:],round(d),len(S)))
        B[I[v],...,:3]=e.clip(0,255).round();B[I[v],...,3]=255
    print(len(cel),'bloques; dudosos',mal)
    pickle.dump((K,F),open(sys.argv[2]+'.pkl','wb'));np.save(sys.argv[2]+'.npy',B)
    Image.fromarray(Y.clip(0,255).astype('u1')).resize((mw*32,mh*32)).save('arb-mapa.png')
