# lo liso del original vuelve a ser liso; los bloques inventados se apartan. Salida: f/NNN-II.rgba y trozos.lst
import json,os,numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter as G, minimum_filter as mi, maximum_filter as ma
from concurrent.futures import ProcessPoolExecutor
from prepara import mapa
W=os.environ['TALLER']+'/'
B=lambda x0,y0,x1,y1:{(x,y) for x in range(x0,x1+1) for y in range(y0,y1+1)}
T=B(0,0,7,7)
MAL={(127,15):B(3,2,6,6)|B(0,0,2,6),(122,1):B(4,5,6,6),(117,15):B(2,4,4,6)|B(3,0,6,1),(121,15):B(4,3,6,5),(113,3):B(3,0,6,6),(120,0):B(3,4,6,6),(112,15):B(0,3,2,5),(103,3):B(0,2,2,4),
(115,15):B(1,1,5,5),(118,0):B(0,0,6,6),(118,14):B(0,4,1,6)|B(3,0,6,6),(112,12):T,(103,0):T,(118,1):B(5,2,6,5),(105,3):B(0,3,6,6)|B(4,0,6,6),(111,14):B(2,2,5,5),(126,6):T,(126,7):T}
def hace(t):
    o=mapa(t['mapa'],t['x'],t['y'],t['w'],t['h']);r=np.asarray(Image.open('n/%03d-%02d.png'%(t['n'],t['i'])).convert('RGB')).astype(float)
    if t['n']>100:   # el canto de cada trozo trae a veces una raya
        i=np.clip(np.arange(r.shape[0]),3,r.shape[0]-4);j=np.clip(np.arange(r.shape[1]),3,r.shape[1]-4);r=r[i][:,j]
    u=(o.astype(int)@np.array([65536,256,1]))
    liso=(mi(u,7)==ma(u,7));liso=ma(liso.astype('u1'),5)>0   # a un punto del borde
    k=np.clip(G(np.kron(liso.astype(float),np.ones((4,4))),2.5)*1.2,0,1)[...,None];l=np.kron(o,np.ones((4,4,1)))
    l=np.where(k>0,l,0);q=r*(1-k)+l*k
    a=np.dstack([q.round().astype('u1'),np.full(q.shape[:2],255,'u1')]);a.tofile('f/%03d-%02d.rgba'%(t['n'],t['i']))
    e=np.array(t['e']);m=e>8
    for x,y in MAL.get((t['n'],t['i']),()):
        if y<m.shape[0] and x<m.shape[1]: m[y,x]=1
    return '%s %d %d %d %d 2 f/%03d-%02d.rgba %s\n'%(t['mapa'],t['x'],t['y'],m.shape[1],m.shape[0],t['n'],t['i'],''.join('01'[int(v)] for v in m.ravel()))
if __name__=='__main__':
    os.makedirs('f',exist_ok=True);R=json.load(open('trozos.json'));L=[]
    for n,l in enumerate(open(os.environ['ARK']+'/tools/taller/laminas.txt')):
        m,x,y,c=l.split();a=np.asarray(Image.open('/home/user/la-caja-de-ark/app/src/main/assets/mundo/%02d.webp'%(n+1)).convert('RGBA'));a.tofile('f/%03d-00.rgba'%(n+1));L.append('%s %s %s 32 32 %s f/%03d-00.rgba %s\n'%(m,x,y,c,n+1,'0'*1024))
    with ProcessPoolExecutor(4) as E: S=list(E.map(hace,R,chunksize=8))
    # las del mundo, de una pieza
    for n in range(9,20):
        q=[(t,s.split()) for t,s in zip(R,S) if t['n']==n];x0=min(t['x'] for t,_ in q);y0=min(t['y'] for t,_ in q)
        w=max(t['x']-x0+int(s[3]) for t,s in q);h=max(t['y']-y0+int(s[4]) for t,s in q);A=np.zeros((h*64,w*64,4),'u1');m=np.zeros((h,w),int)
        for t,s in q:
            a=np.fromfile(s[6],'u1').reshape(int(s[4])*64,int(s[3])*64,4);Y,X=t['y']-y0,t['x']-x0;A[Y*64:Y*64+a.shape[0],X*64:X*64+a.shape[1]]=a;m[Y:Y+int(s[4]),X:X+int(s[3])]=np.array([int(c) for c in s[7]]).reshape(int(s[4]),-1)
        A.tofile('f/%03d.rgba'%n);L.append('%s %d %d %d %d 2 f/%03d.rgba %s\n'%(t['mapa'],x0,y0,w,h,n,''.join(map(str,m.ravel()))))
    L+=[s for t,s in zip(R,S) if t['n']>100];open('trozos.lst','w').writelines(L);print(len(L),'trozos,',sum(l.split()[7].count('1') for l in L),'bloques apartados')
