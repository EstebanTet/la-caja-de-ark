# agua.py <entrada> <salida>: el agua de la segunda torre (cascadas y piscinas) con las ondas del juego, y la sombra de arriba sin tramado
import numpy as np,pickle,sys,subprocess,os
from scipy import ndimage as nd
from mira import claves,C
ent,sal=sys.argv[1:3];K,F=pickle.load(open(ent+'.pkl','rb'));A=np.load(ent+'.npy');I={int(k):i for i,k in enumerate(K)};T=pickle.load(open('azul.pkl','rb'))
def orig(c):
    m,l,x,y=T[c][0][:4];w,h=C[m][:2];a=np.fromfile('visn/%03X.%d'%(m,l),'<u4').reshape(h*16,w*16)[y*16:y*16+16,x*16:x*16+16];return a&0xffffff
rgb=lambda a:np.stack([a>>s&255 for s in(0,8,16)],-1).astype(float)
def red(a):
    p=np.pad(a,((8,8),(8,8),(0,0)),'wrap').astype('u1');h,w=p.shape[:2];open('_r','wb').write(np.array([w,h],'<i4').tobytes()+np.dstack([p,np.full((h,w),255,'u1')]).tobytes());subprocess.check_call(['./agr','_r','_ro']);o=np.fromfile('_ro','u1').reshape(h*4,w*4,4)[32:-32,32:-32,:3].astype(float);os.remove('_r');os.remove('_ro');return o
B=[next(c for c in T if T[c][0][0]==0x108 and T[c][0][4]==q) for q in(91,21)];P=[];rng=np.random.default_rng(2)
for n,c in enumerate(B):
    o=rgb(orig(c));t=red(o);s=(1.5,1.3) if n==0 else (1.7,1.2);b=nd.gaussian_filter(t,(s[0],s[1],0),mode='wrap');f=nd.gaussian_filter(t,(9,9,0),mode='wrap')
    b=f+(b-f)*1.15                                                     # las ondas, blandas pero con su fuerza
    L=b.mean(-1);g=np.gradient(np.pad(L,4,'wrap'),axis=0)[4:-4,4:-4];b=b+np.clip(-g,0,6)[...,None]*np.array([2.2,2.,1.4])  # el filo de arriba de cada onda, con su brillo
    gr=nd.gaussian_filter(rng.normal(0,1,(64,64)),(4,.9) if n else (1.1,3.5),mode='wrap');P.append((o,np.clip(b+(gr/gr.std()*2.2)[...,None],0,255)))
W_=set(int(v) for c in B for v in np.unique(orig(c)))
for c in T:
    if not 0x108<=T[c][0][0]<=0x10c: continue
    a=orig(c);o=rgb(a);agua=np.isin(a,list(W_));lum=o.mean(-1);osc=o.max(-1)<60;am=(o[...,0]>o[...,2]*1.3)&(o[...,0]>60)
    err=[np.abs(p[0]-o)[agua].mean() for p in P];t=P[int(np.argmin(err))][1];po=P[int(np.argmin(err))][0]
    v=nd.uniform_filter(agua.astype(float),3,mode='nearest');alto=np.zeros((16,16),bool);alto[:11]=1
    M=agua|(v>.42)&(osc|am&alto);lis=nd.uniform_filter(lum*M,(3,5),mode='nearest')/np.maximum(nd.uniform_filter(po.mean(-1)*M,(3,5),mode='nearest'),1)
    som=np.where(nd.uniform_filter((M&(osc|am)).astype(float),3,mode='nearest')>.15,lis,1.);som=np.clip(som,.3,1)
    # por columnas o filas enteras, sin el dibujo del tramado
    som4=nd.zoom(nd.gaussian_filter(som,.8,mode='nearest'),4,order=1,mode='nearest',grid_mode=True)[...,None]
    M4=nd.gaussian_filter(np.repeat(np.repeat(M,4,0),4,1).astype(float),1.3,mode='nearest');M4=np.clip((M4-.3)/.4,0,1);i=I[c];q=A[i].astype(float)
    az=np.clip((q[...,2]-q[...,0]*1.15-6)/20,0,1);obj=~M&~osc&~(am&alto&(v>.2));obj4=nd.gaussian_filter(np.repeat(np.repeat(obj,4,0),4,1).astype(float),2);M4=np.maximum(M4*(1-np.clip(obj4*1.5-.2,0,1)*(1-az)),az)[...,None]
    q[...,:3]=q[...,:3]*(1-M4)+t*som4*M4;neg=nd.binary_opening(np.pad(osc&~M,2,'edge'),np.ones((4,4)))[2:-2,2:-2];n4=np.clip((nd.gaussian_filter(np.repeat(np.repeat(neg,4,0),4,1).astype(float),1,mode='nearest')-.3)/.4,0,1)[...,None]
    if neg.sum()>30: q[...,:3]=q[...,:3]*(1-n4)+np.median(o[neg],0)*n4
    A[i]=q.round().clip(0,255).astype('u1')
np.save(sal+'.npy',A);pickle.dump((K,F),open(sal+'.pkl','wb'))
