# fino.py: los trazos de los enemigos grandes, a la mitad de gruesos. Las manchas oscuras se quedan como están
import numpy as np
from PIL import Image
from scipy import ndimage as nd
def disco(r): n=int(np.ceil(r));y,x=np.mgrid[-n:n+1,-n:n+1];return x*x+y*y<=r*r+.01
def fino(o,cuanto=1.0,S=3):
    """[o] a 4 puntos por cada uno de la consola, RGBA; [cuanto]: lo que se quita por cada lado del trazo, en esos puntos."""
    h,w=o.shape[:2];P=6;o=np.pad(o,((P,P),(P,P),(0,0)));A=o[...,3:].astype(np.float32)/255;t=((w+2*P)*S,(h+2*P)*S)
    g=lambda z:np.asarray(Image.fromarray(z).resize(t,Image.BICUBIC));p=np.dstack([g(o[...,i].astype(np.float32)*A[...,0]) for i in range(3)]+[g(A[...,0])])
    a=p[...,3].clip(0,1);C=(p[...,:3]/np.maximum(a,.02)[...,None]).clip(0,255);L=C@[.3,.59,.11];dentro=a>.5
    # oscuro frente a lo que tiene alrededor
    alr=nd.maximum_filter(np.where(dentro,L,0),size=9*S);osc=dentro&(L<np.maximum(38,alr*.34))
    gordo=nd.binary_dilation(nd.binary_erosion(osc,disco(3.3*S),iterations=1),disco(4.2*S));linea=osc&~gordo
    r=cuanto*S;claro=dentro&~osc
    # por dentro: el color del vecino claro más cercano entra en el trazo
    d,(iy,ix)=nd.distance_transform_edt(~claro,return_indices=True);entra=linea&(d<=r)
    N=C.copy();N[entra]=C[iy,ix][entra]
    # por fuera: el contorno se recoge, sin comerse lo que es todo trazo
    f=nd.distance_transform_edt(dentro);borde=nd.binary_dilation(linea,disco(r))&(f<=r*.9)&dentro
    cerca=nd.distance_transform_edt(~claro)<=7*S;quita=borde&linea&cerca
    na=np.where(quita,0,a);na=nd.gaussian_filter(na.astype(np.float32),.35*S);na=np.where(a>.98,na,np.minimum(a,na))
    N=np.stack([nd.gaussian_filter(N[...,i],.3*S) for i in range(3)],-1)
    q=np.dstack([N*na[...,None],na[...,None]]).reshape(h+2*P,S,w+2*P,S,4).mean((1,3))
    al=q[...,3];c=q[...,:3]/np.maximum(al,.02)[...,None];z=np.dstack([c.clip(0,255),al*255]).round().astype('u1');z[z[...,3]<12]=0
    return z[P:-P,P:-P]
def afina(f): return f[:3]+(fino(f[3],1.15),)
if __name__=='__main__':
    import pickle,sys
    F,T,Q=pickle.load(open('monstruos.pkl','rb'));want=sys.argv[1:] or ['110_5_0','110_6_1','110_0_3','156','108','162','111']
    im=[]
    for w in want:
        f=next(x for x in F if x[0]==w or x[0].startswith(w+'_'))
        o=f[3]
        for z in (o,fino(o,1.15)):
            v=Image.new('RGB',z.shape[1::-1],(92,100,78));i=Image.fromarray(z);v.paste(i,(0,0),i);im.append(v)
    w0=max(i.width for i in im[:])+8;rows=[im[i:i+2] for i in range(0,len(im),2)];H=sum(r[0].height+8 for r in rows);S=Image.new("RGB",(w0*3,H));y=0
    for r in rows:
        for k,i in enumerate(r): S.paste(i,(k*w0,y))
        y+=r[0].height+8
    S.save('../sub.png');print(S.size)
