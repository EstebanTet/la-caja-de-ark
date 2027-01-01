# monstruos.py: los enemigos grandes, de las láminas de paquete7 que vuelven redibujadas; lo que no ha vuelto, de su boceto
import json,os,numpy as np
from PIL import Image
from scipy import ndimage as nd
from concurrent.futures import ProcessPoolExecutor
from atlasg import rd,pat,limpia
I='paquete7/vuelta/%02d.jpg'
VUELTA={n:n for n in range(1,13) if os.path.exists(I%n)}
B='../envio/10-enemigos-grandes/enemigos-%02d.png'
P=json.load(open('paquete7/sitios.json'));M=3
# los pasos casi iguales que se quitaron antes de hacer las láminas: cada uno, con el que sí está
for _s,_k,_r in json.load(open('enem.json')):
    for _i,(_j,_d) in _r.items(): P['iguales'].setdefault(_i,_j)
def raiz(j):
    for _ in range(6):
        if j not in P['iguales']: break
        j=P['iguales'][j]
    return j
def orig():
    r={};de={}
    for h,a in rd('es'):
        ys,xs=np.where(a!=0)
        if len(ys): r['%d_%d_%d'%tuple(h[:3])]=(h,a[ys.min():ys.max()+1,xs.min():xs.max()+1],int(xs.min()),int(ys.min()))
    return r
def lamina(s):
    n,K=s['lamina'],s['k'];b=np.asarray(Image.open(B%n).convert('RGB')).astype(np.float32)
    v=n in VUELTA;r=np.asarray(Image.open(I%VUELTA[n]).convert('RGB').resize((2048,2048),Image.LANCZOS)).astype(np.float32) if v else b
    c,a=limpia(r);mb=np.minimum(b[...,0],b[...,2])-b[...,1]<150;out=[];inf=[]
    for id,x,y in s['dibujos']:
        h,w=O[id][1].shape;q=M*K;y0,x0=y*K,x*K;H,Wd=h*K,w*K
        g=lambda z,dy=0,dx=0:z[y0-q*0+0:y0+H,x0:x0+Wd] if 0 else np.pad(z,((32,32),(32,32))+((0,0),)*(z.ndim-2),mode='constant')[y0-q+32+dy:y0+H+q+32+dy,x0-q+32+dx:x0+Wd+q+32+dx]
        m=g(mb).astype(np.float32);e=(9,0,0)
        if v:   # donde mejor case con el boceto: la lámina puede venir movida unos puntos
            L=np.pad(b.mean(-1),32,constant_values=170);R=np.pad(r.mean(-1),32,constant_values=170);f=lambda z,dy,dx:z[y0-q+32+dy:y0+H+q+32+dy,x0-q+32+dx:x0+Wd+q+32+dx]
            z=f(L,0,0);e=min((float(np.abs(z-f(R,dy,dx)).mean()),dy,dx) for dy in range(-7,8) for dx in range(-7,8))
        A=g(a,e[1],e[2]).copy();C=g(c,e[1],e[2])
        dentro=nd.binary_erosion(m>.5,iterations=6);fuera=~nd.binary_dilation(m>.5,iterations=7)
        raw=g(r,e[1],e[2]);hueco=dentro&(A<.5);A[dentro]=1;A[fuera]=0;C=np.where(hueco[...,None],raw,C)
        p=np.dstack([C*A[...,None],A*255]).astype(np.float32);t=((w+2*M)*4,(h+2*M)*4);p=np.stack([np.asarray(Image.fromarray(p[...,i]).resize(t,Image.BOX if K<4 else Image.LANCZOS)) for i in range(4)],-1)
        A=p[...,3].clip(0,255);A[A<12]=0;C=(p[...,:3]/np.maximum(p[...,3:],1)*255).clip(0,255);C[A==0]=0
        # el magenta que no tiene el original ahí cerca es del fondo
        a0=np.pad(O[id][1],M);z=[(a0>>t&255).astype(float) for t in (0,8,16)];mg=np.where(a0!=0,np.minimum(z[0],z[2])-z[1],-99);mg=np.maximum(np.repeat(np.repeat(nd.grey_dilation(mg,size=(3,3)),4,0),4,1),0)+3
        de=np.clip(np.minimum(C[...,0],C[...,2])-C[...,1]-mg,0,255);C[...,0]-=de;C[...,2]-=de;A=np.where(de>60,A*np.clip(1-(de-60)/90,0,1),A);A[A<12]=0;C[A==0]=0
        ys,xs=np.where(A>0);bb=xs.min(),ys.min(),xs.max()+1,ys.max()+1
        o=np.dstack([C,A]).round().astype('u1')[bb[1]:bb[3],bb[0]:bb[2]];out.append((id,int(bb[0])-M*4,int(bb[1])-M*4,o));inf.append((id,round(e[0],1),e[1],e[2],int(hueco.sum())))
    return out,inf
def encaja(a,b):   # dónde va [b] para tapar [a], y si girado
    m=(9e9,0,0,0)
    for mi,f in ((0,b),(1,b[:,::-1])):
        for y in range(-4,a.shape[0]-f.shape[0]+5):
            for x in range(-4,a.shape[1]-f.shape[1]+5):
                H=max(a.shape[0],y+f.shape[0])+5;W=max(a.shape[1],x+f.shape[1])+5;A=np.zeros((H+5,W+5),'<u4');Z=A.copy();A[5:5+a.shape[0],5:5+a.shape[1]]=a;Z[5+y:5+y+f.shape[0],5+x:5+x+f.shape[1]]=f
                d=((A!=0)!=(Z!=0)).sum()*3+(A!=Z).sum();m=min(m,(int(d),mi,x,y))
    return m
O=orig()
def hazlas(ya=()):
    with ProcessPoolExecutor(3) as E: R=list(E.map(lamina,P['laminas']))
    F=[f for o,_ in R for f in o]
    from fino import afina
    with ProcessPoolExecutor(3) as E: F=list(E.map(afina,F,chunksize=8))
    T={f[0]:O[f[0]][1].shape[::-1] for f in F};de={}
    for id in T:
        a=O[id][1];A,Z=pat(a),pat(a[:,::-1]);de.setdefault(min(A,Z),(id,A<=Z,A==Z,0,0,0))
    for i,j in P['iguales'].items():
        a=O[i][1];A,Z=pat(a),pat(a[:,::-1]);k=min(A,Z)
        j=raiz(j)
        if k in de or j not in T: continue
        _,mi,x,y=encaja(a,O[j][1]);de[k]=(j,A<=Z,A==Z,mi,x,y)
    Q=[]
    for id,(h,a,x0,y0) in O.items():
        A,Z=pat(a),pat(a[:,::-1]);r=de.get(min(A,Z))
        if not r: continue
        g=0 if r[2] else int((A<=Z)!=r[1]);x=r[4] if not g else a.shape[1]-r[4]-T[r[0]][0]
        Q.append((h[0],h[3],r[0],r[3]^g,x0+x+h[4]-h[6],y0+r[5]+h[5]-h[7],h[8]))
    return F,T,Q,[i for _,z in R for i in z]
if __name__=='__main__':
    F,T,Q,inf=hazlas();print(len(F),len(Q),sorted({q[0] for q in Q}))
    print('movidas',[i for i in inf if abs(i[2])>2 or abs(i[3])>2]);print('peor',sorted(inf,key=lambda e:-e[1])[:12]);print('huecos',[i for i in inf if i[4]>40][:20])
    import atlasg as G;y={(p[0],p[1]) for p in G.pasos};print('ya estaban',sum((q[0],q[1]) in y for q in Q))
    import pickle;pickle.dump((F,T,Q),open('monstruos.pkl','wb'))
