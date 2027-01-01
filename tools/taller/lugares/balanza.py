# balanza.py: la balanza de las mesas: la recta como esta, y las dos inclinadas hechas de ella
import numpy as np
from scipy import ndimage as nd
CX=29.7
RECTA=(2969,25912);IZQ=(25909,25910);DER=(25908,25911)
def hazlo(T):
    R=np.vstack([T[i][...,:3] for i in RECTA]).astype(np.float32);y,x=np.mgrid[:128,:64].astype(np.float32);dx=x+.5-CX
    gris=R.max(-1)-R.min(-1);zona=(y>41)&(y<97)
    m=zona&((gris>42)|(R.min(-1)<165));m=nd.binary_dilation(m,iterations=2)&zona
    # el mantel sin nada: de arriba abajo entre lo que hay limpio encima y debajo
    tela=R.copy()
    a=np.median(R[37:41],0);b=np.median(R[99:106],0);a=nd.gaussian_filter1d(a,6,axis=0);b=nd.gaussian_filter1d(b,6,axis=0);t=np.clip((y-39)/62,0,1)[...,None];F=a[None]*(1-t)+b[None]*t
    k=nd.gaussian_filter((nd.binary_dilation(zona&((gris>42)|(R.min(-1)<200)),iterations=4)&(y>40)).astype(np.float32),1.5)[...,None];tela=R*(1-k)+F*k
    # la sombra, la misma a los dos lados, debajo de la peana
    s=np.exp(-(((dx)/15)**2+((y-89)/3.2)**2)*1.4)[...,None]*.42;tela=tela*(1-s)+np.array([128,124,176])*s
    lado=np.abs(dx)>12.5;peana=(y>79)&lado
    obj=zona&((gris>42)|(R.min(-1)<165))&~peana&~((y>92));l,n=nd.label(obj,np.ones((3,3)));c=np.bincount(l.ravel());obj&=c[l]>40
    dentro=nd.binary_fill_holes(obj);al=nd.gaussian_filter(dentro.astype(np.float32),.55)
    O={}
    for nom,g in (('r',0),('i',1),('d',-1)):
        centro=np.abs(dx)<3.6
        sy=g*4.2*np.clip(dx/17,-1,1);arr=(y<80)&~centro
        ys=np.where(y<79,y-sy,y)
        cap=np.dstack([nd.map_coordinates(R[...,i],[ys,x],order=1,mode='nearest') for i in range(3)]);A=nd.map_coordinates(al*((y<79)|(np.abs(dx)<12)),[ys,x],order=1)
        ce=(np.abs(dx)<3.9)|(y>=78);cap=np.where(ce[...,None],R,cap);A=np.where(ce,al,A)
        # el brazo llega a la columna: junto a ella se mueve menos, que es lo que hace sy
        O[nom]=(tela*(1-A[...,None])+cap*A[...,None]).clip(0,255).round().astype('u1')
    for nom,(i,j) in (('r',RECTA),('i',IZQ),('d',DER)):
        for v,q in ((i,O[nom][:64]),(j,O[nom][64:])): T[v][...,:3]=q
    return O
if __name__=='__main__':
    from PIL import Image
    M=np.load('liso.npy',mmap_mode='r');T={v:np.array(M[v]) for v in RECTA+IZQ+DER};O=hazlo(T);Image.fromarray(np.hstack([O[k] for k in 'ird'])).resize((1152,768),3).save('bz.png')
