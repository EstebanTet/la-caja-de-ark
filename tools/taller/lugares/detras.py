# detras.py <horno> <salida>: donde el juego enseña un color liso detrás de una cosa, el mismo suelo pintado que tiene al lado
# antes, ../anim/detras.py <mapa> deja en qué puntos se ve ese color
import sys,pickle,numpy as np
from collections import Counter
from scipy.ndimage import gaussian_filter as G
from mira import claves,C
K,F=pickle.load(open(sys.argv[1]+'.pkl','rb'));I={k:i for i,k in enumerate(K)};A=np.load(sys.argv[1]+'.npy');B=A.copy();n=0;out=[]
for m in (0xA,0xD4,0x448):
    V,H=np.load('../anim/detras_%03X.npy'%m);w,h=C[m][:2];a=np.fromfile('visn/%03X.0'%m,'<u4').reshape(h*16,w*16);k=claves(a);z=a==0
    b=lambda t:t.reshape(h,16,w,16).sum((1,3))
    nz=b(z);visto=b(V&z);U=set(int(v) for v in k[(visto>3)&(nz<256)].ravel() if v);llenos={int(v) for v in k[nz==0].ravel()}
    verde=lambda q:q in I and (lambda c:c[1]>c[0] and c[1]>c[2]*1.2)(A[I[q]][...,:3].mean((0,1)))
    hueco={};[hueco.setdefault(int(k[y,x]),z[y*16:y*16+16,x*16:x*16+16]) for y,x in np.ndindex(h,w)]
    cnt=Counter(int(v) for v in k.ravel())
    voto={}
    for y,x in np.ndindex(h,w):
        v=int(k[y,x])
        if v not in U: continue
        c=z[y*16:y*16+16,x*16:x*16+16]
        for dy,dx,e in((-1,0,c[0]),(1,0,c[-1]),(0,-1,c[:,0]),(0,1,c[:,-1])):
            if 0<=y+dy<h and 0<=x+dx<w and e.any():
                q=int(k[y+dy,x+dx])
                if q in llenos and cnt[q]>30 and verde(q): voto.setdefault(v,Counter())[q]+=int(e.sum())
    suelo=Counter()
    for v in voto.values(): suelo.update(v)
    if not suelo: print(hex(m),'nada',len(U));continue
    comun=suelo.most_common(1)[0][0]
    for v in U:
        i=I.get(v)
        if i is None: continue
        q=voto[v].most_common(1)[0][0] if v in voto else comun;al=B[i,...,3:].astype(np.float32)/255
        if al.min()>.99: continue
        d=hueco[v].repeat(4,0).repeat(4,1);r=np.zeros((64,64),bool);r[:3]=r[-3:]=1;r[:,:3]=r[:,-3:]=1;al[d&r]=0
        B[i,...,:3]=(B[i,...,:3]*al+B[I[q]][...,:3]*(1-al)).round();B[i,...,3]=255;n+=1;out.append(v)
    print(hex(m),len(U),suelo.most_common(3))
pickle.dump((K,F),open(sys.argv[2]+'.pkl','wb'));np.save(sys.argv[2]+'.npy',B);print(n,'bloques')
