# detras_ve.py <mapa>: recorre un lugar en el emulador y apunta en qué puntos se ve el color de detrás de todo (lo lee detras.py)
import sys
from lanza3 import *
import pickle,time
# detras.py <mapa> : en qué puntos del mapa se ve el color de detrás de todo
meta={}
for l in open('../mundo/metas.txt'): a=l.split();meta.setdefault(int(a[0],16),(int(a[1]),int(a[2])))
aqui=os.getcwd();os.chdir('../lugares');sys.path.insert(0,'.');from mira import C as CC;os.chdir(aqui)
m=int(sys.argv[1],16);w,h=CC[m][:2];V=np.zeros((h*16,w*16),bool);H=np.zeros_like(V);t0=time.time()
ys=range(100,h*16,190);xs=range(150,w*16,300);Q=[(x,y) for y in ys for x in xs]
go(e,m,*meta[m],120)
for x,y in Q:
    if time.time()-t0>85: print('corta');break
    e.poke(0x1000,x,2);e.poke(0x1002,y,2);e.run(50)
    b,*q=e.frame;a=np.frombuffer(b,'<u4');a=a.reshape(224,-1)[:,:q[0]];t=(a>>24&15)==7
    nn=now();cx=s16(0x81e);cy=s16(0x822)
    ox=cx-(nn[0]-nn[1] if q[0]==342 else 0)
    for j in range(224):
        Y=cy+j+1
        if 0<=Y<h*16:
            x0=max(0,-ox);x1=min(q[0],w*16-ox)
            if x1>x0: V[Y,ox+x0:ox+x1]|=t[j,x0:x1];H[Y,ox+x0:ox+x1]=1
print(hex(m),len(Q),'visto',H.mean(),'detras',V.sum(),now())
np.save('detras_%03X.npy'%m,np.stack([V,H]))
