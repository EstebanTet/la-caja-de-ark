# entrada.py <entrada> <salida>: el cielo y los cristales de detrás de las torres
import numpy as np,pickle,sys,subprocess,os
from PIL import Image
from scipy import ndimage as nd
from mira import claves,C
ent,sal=sys.argv[1:3];K,F=pickle.load(open(ent+'.pkl','rb'));K=list(K);I={int(k):i for i,k in enumerate(K)};A=np.load(ent+'.npy')
S=np.asarray(Image.open('../ultimas-hechas/59.jpg').convert('RGB'));u=1984/1000
x0,x1,y0,y1=[int(v*u) for v in(292,993,15,672)];M=S[y0-6:y1+6,x0-6:x1+6];bl=(M.min(-1)<200);ys=np.nonzero(bl.mean(1)>.9)[0];xs=np.nonzero(bl.mean(0)>.9)[0];M=M[ys[0]+1:ys[-1],xs[0]+1:xs[-1]];print(M.shape)
s=np.asarray(Image.fromarray(M).resize((1024,960),3)).astype(float)
a=np.fromfile('visn/100.1','<u4').reshape(1024,512)[:256,:256];o=np.stack([a>>t&255 for t in(0,8,16)],-1).astype('u1')[:240]
p=np.pad(o,((8,8),(8,8),(0,0)),'edge');p[8:-8,:8]=o[:,-8:];p[8:-8,-8:]=o[:,:8]
open('_r','wb').write(np.array([272,256],'<i4').tobytes()+np.dstack([p,np.full((256,272),255,'u1')]).tobytes());subprocess.check_call(['./agr','_r','_ro']);b=np.fromfile('_ro','u1').reshape(1024,1088,4)[32:-32,32:-32,:3].astype(float);os.remove('_r');os.remove('_ro')
g=lambda v,t:nd.gaussian_filter(v,(t,t,0),mode='nearest')
d=np.clip(g(s,2.2)-g(b,2.2),-45,45);r=g(b,.7)+d;f=np.clip(1-g(np.abs(s-b).mean(-1,keepdims=True),5)/60,0,1);r=(r+.35*f*(s-g(s,2.2))).clip(0,255)
# los dos lados casan: el cielo da la vuelta
e=np.clip(1-np.minimum(np.arange(1024),1023-np.arange(1024))/24,0,1)[None,:,None]*.5;r=r*(1-e)+r[:,::-1]*e
k=claves(a.copy()) if 0 else None
n=0;Z=[]
for m in(0x100,0x107,0x10e,0x115,0x11c):
    for l in(0,1):
        q=np.fromfile('visn/%03X.%d'%(m,l),'<u4').reshape(1024,512);k=claves(q)
        for y in range(15):
            for x in range(16):
                c=int(k[y,x])
                if not c or ((q[y*16:y*16+16,x*16:x*16+16]^a[y*16:y*16+16,x*16:x*16+16])&0xffffff).any(): continue
                t=np.dstack([r[y*64:y*64+64,x*64:x*64+64],np.full((64,64),255.)]).round().astype('u1')
                if c in I:
                    if I[c]<len(A): A[I[c]]=t
                else: I[c]=len(K);K.append(c);Z.append(t);F[c]=F[next(iter(F))];n+=1
print('nuevos',n);A=np.concatenate([A,np.array(Z)]) if Z else A
np.save(sal+'.npy',A);pickle.dump((K,F),open(sal+'.pkl','wb'))
V=Image.new('RGB',(1800,1000));V.paste(Image.fromarray(r.round().astype('u1')),(0,0));V.paste(Image.fromarray(o).crop((60,90,246,240)).resize((744,600),0),(1040,0));V.save('q.png')
