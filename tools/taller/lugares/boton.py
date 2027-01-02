# boton.py <entrada> <salida>: los interruptores de la segunda y la tercera torre
import numpy as np,pickle,sys
from PIL import Image
from scipy import ndimage as nd
from mira import claves,C
from fachada import grande
ent,sal=sys.argv[1:3];K,F=pickle.load(open(ent+'.pkl','rb'));I={int(k):i for i,k in enumerate(K)};A=np.load(ent+'.npy');ya={}
for m,l,x,y in((0x109,1,16,8),(0x109,1,31,8),(0x10a,1,8,15),(0x10a,1,39,15),(0x10a,1,8,30),(0x10a,1,39,30),(0x10c,1,24,31),(0x110,1,18,36),(0x110,1,29,36),(0x112,1,20,10),(0x112,1,27,10)):
    w,h=C[m][:2];a=np.fromfile('visn/%03X.%d'%(m,l),'<u4').reshape(h*16,w*16);k=claves(a)
    c=int(k[y,x])
    if c in ya: continue
    ya[c]=(hex(m),x,y);z=a[y*16-16:y*16+32,x*16-16:x*16+32];rgb=np.stack([z>>s&255 for s in(0,8,16)],-1)
    col,_=grande(rgb,np.ones((48,48),bool),None,.7);q=col[64:128,64:128].copy()
    b=rgb[16:32,16:32].astype(int);R=(b[...,0]>90)&(b[...,1]<60)&(b[...,2]<60);ys,xs=np.nonzero(R);cy,cx=(ys.min()+ys.max()+1)*2,(xs.min()+xs.max()+1)*2;ry,rx=(ys.max()-ys.min()+1)*2,(xs.max()-xs.min()+1)*2
    Y,X=np.mgrid[:64,:64]+.5;d=np.hypot((Y-cy)/ry,(X-cx)/rx);al=np.clip((1.02-d)*rx/1.5+.5,0,1)[...,None];luz=np.clip(1-np.hypot((Y-cy+ry*.45)/(ry*.5),(X-cx+rx*.3)/(rx*.5)),0,1);sube=np.clip((cy+ry-Y)/(2*ry),0,1)
    rojo=np.stack([118+62*(1-d.clip(0,1)**2)+40*(1-sube)*(d>.7)+75*luz,8+14*(1-d.clip(0,1))+95*luz**1.5,10+14*(1-d.clip(0,1))+85*luz**1.5],-1);borde=np.clip((d-.84)/.16,0,1)[...,None];rojo=rojo*(1-.55*borde)
    q=q*(1-al)+rojo*al;A[I[c],...,:3]=q.round().clip(0,255).astype('u1')
print(ya);np.save(sal+'.npy',A);pickle.dump((K,F),open(sal+'.pkl','wb'))
if 1:
    S=Image.new('RGB',(1300,400))
    for n,(m,l,x,y) in enumerate(((0x109,1,16,8),(0x10a,1,8,15),(0x112,1,20,10))):
        w,h=C[m][:2];a=np.fromfile('visn/%03X.%d'%(m,l),'<u4').reshape(h*16,w*16);k=claves(a);p=Image.new('RGB',(192,192))
        for j in range(3):
            for i in range(3):
                t=I.get(int(k[y-1+j,x-1+i]))
                if t is not None:p.paste(Image.fromarray(A[t][...,:3]),(i*64,j*64))
        S.paste(p.resize((384,384)),(n*400,0))
    S.save('q.png')
