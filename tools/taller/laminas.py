# Prepara las láminas que vuelven dibujadas (ver «Escenarios redibujados» en docs/NOTAS.md). Se usa desde otro guion:
#   revisa(original, dibujada)            cuánto se desvía, en puntos del juego
#   injerta(A, claves A, B, claves B, zona)  rehace una zona de A con las mismas piezas de B
#   rellena(dibujada, original, césped)   los huecos negros, con el césped de (columna, fila, lado)
#   iguala(dibujada, n, claves, previas)  los colores, por los bloques que comparte con las anteriores
import numpy as np
from collections import defaultdict
from PIL import Image, ImageFilter
from scipy.ndimage import binary_dilation, gaussian_filter

def g(im): 
    a=np.asarray(im.convert('L').filter(ImageFilter.GaussianBlur(4)),float); gy,gx=np.gradient(a); return np.hypot(gx,gy)
def shift(a,b):
    a=a-a.mean();b=b-b.mean();w=np.hanning(a.shape[0])[:,None]*np.hanning(a.shape[1])[None]
    A=np.fft.fft2(a*w);B=np.fft.fft2(b*w);c=np.fft.ifft2(A.conj()*B).real
    n=20;c=np.roll(c,(n,n),(0,1))[:2*n+1,:2*n+1];y,x=np.unravel_index(c.argmax(),c.shape);return x-n,y-n

def revisa(orig,img):
    o=Image.open(orig).convert('RGB');r=Image.open(img).convert('RGB').resize((2048,2048),Image.LANCZOS)
    A,B=g(o),g(r);S=256;L=[]
    for y in range(0,1793,128):
        for x in range(0,1793,128):
            if A[y:y+S,x:x+S].mean()<1.5: continue
            dx,dy=shift(A[y:y+S,x:x+S],B[y:y+S,x:x+S]);L.append((np.hypot(dx,dy)/4,x//64,y//64,dx/4,dy/4))
    d=np.array([l[0] for l in L]);print(orig,'entera',tuple(float(v/4) for v in shift(A,B)),'mediana %.2f p90 %.2f max %.2f'%(np.median(d),np.percentile(d,90),d.max()));print('  más de 1:',[tuple(round(float(v),1) for v in l) for l in L if l[0]>1])
    return o,r

def medias(a): return a.reshape(32,64,32,64,3).mean((1,3)).reshape(-1,3)
def iguala(img,n,K,previas):
    a=np.asarray(Image.open(img).convert('RGB').resize((2048,2048),Image.LANCZOS),float)
    ref={}
    for i,p in enumerate(previas):
        for k,m in zip(K[i],medias(np.asarray(Image.open(p).convert('RGB'),float))):
            if k: ref.setdefault(int(k),[]).append(m)
    X=[];Y=[];M=medias(a);mio={}
    for k,m in zip(K[n],M):
        if int(k) in ref: mio.setdefault(int(k),[]).append(m)
    for k in mio: X.append(np.mean(mio[k],0));Y.append(np.mean(ref[k],0))
    X,Y=np.array(X),np.array(Y);print(len(X),'bloques comunes; diferencia antes',np.abs(X-Y).mean(0).round(1))
    out=a.copy()
    if len(X)>=8:
        for c in range(3):
            s=np.clip((X[:,c]*Y[:,c]).sum()/(X[:,c]**2).sum(),.8,1.25);out[...,c]=a[...,c]*s;print('  canal',c,'x%.3f'%s)
        print('  después',np.abs(X*[(X[:,c]*Y[:,c]).sum()/(X[:,c]**2).sum() for c in range(3)]-Y).mean(0).round(1))
    return Image.fromarray(np.clip(out,0,255).astype('uint8'))

def injerta(A,ka,B,kb,zona,minimo=2):
    ka=ka.reshape(32,32);kb=kb.reshape(32,32);x0,y0,x1,y1=zona
    where=defaultdict(list)
    for y in range(32):
        for x in range(32):
            if kb[y,x]: where[kb[y,x]].append((x,y))
    left={(x,y) for y in range(y0,y1) for x in range(x0,x1) if ka[y,x] in where};no=[(x,y) for y in range(y0,y1) for x in range(x0,x1) if ka[y,x] and (x,y) not in left]
    M=A.reshape(32,64,32,64,3).mean((1,3));left={(x,y) for x,y in left if M[y,x,0]>M[y,x,1]-2}  # el césped se queda
    out=A.copy()
    while left:
        P=defaultdict(list)
        for (x,y) in left:
            for (u,v) in where[ka[y,x]]: P[(u-x,v-y)].append((x,y))
        (dx,dy),c=max(P.items(),key=lambda e:len(e[1]))
        if len(c)<minimo: break
        for x,y in c: out[y*64:y*64+64,x*64:x*64+64]=B[(y+dy)*64:(y+dy)*64+64,(x+dx)*64:(x+dx)*64+64];left.discard((x,y))
    return out,no+list(left)

def rellena(img,orig,cesped):
    a=np.asarray(img.convert('RGB').resize((2048,2048),Image.LANCZOS),float);o=np.asarray(Image.open(orig).convert('RGB').resize((512,512),Image.NEAREST)).astype(int)
    hueco=np.kron((o.sum(-1)<30),np.ones((4,4)))>0
    cerca=binary_dilation(hueco,iterations=5)
    oscuro=a.max(-1)<78
    # lo negro que toca un hueco; el trazo fino del borde se queda
    quita=hueco&(a.max(-1)<95)|cerca&oscuro&binary_dilation(hueco&oscuro,iterations=3)
    c,f,n=cesped;t=a[f*64:(f+n)*64,c*64:(c+n)*64]
    y,x=np.mgrid[0:2048,0:2048];g=t[y%(n*64),x%(n*64)]*.93
    m=np.clip(gaussian_filter(quita.astype(float),1.0)*1.25,0,1)[...,None];m=np.where(quita[...,None],np.maximum(m,.9),m)
    print(orig,'%.2f%%'%(quita.mean()*100));return Image.fromarray((a*(1-m)+g*m).astype('uint8'))
