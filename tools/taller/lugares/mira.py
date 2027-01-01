import sys,pickle,numpy as np
from PIL import Image
C={int(l.split()[0],16):[int(x) for x in l.split()[1:]] for l in open('capas.txt')}
def claves(a):   # a: puntos uint32 (H,W)
    h,w=a.shape[0]//16,a.shape[1]//16;b=(a&0xffffff).reshape(h,16,w,16).transpose(0,2,1,3).reshape(h*w,256);k=np.full(h*w,2166136261,'u4')
    for i in range(256): k=(k^b[:,i])*np.uint32(16777619);k^=k>>15
    flat=(b==b[:,:1]).all(1);j=np.arange(256);f=((b==0)|(b==0xffffff)).all(1)&(b==b[:,(j>>4&7)*16+(j&7)]).all(1);k[k==0]=1;k[flat|f]=0
    return k.reshape(h,w)
class Horno:
    def __init__(s,n): s.K,s.F=pickle.load(open(n+'.pkl','rb'));s.A=np.load(n+'.npy',mmap_mode='r');s.I={k:i for i,k in enumerate(s.K)}
    def mapa(s,m,k):
        w,h,_,_=C[m];a=np.fromfile('vis/%03X.%d'%(m,k),'<u4').reshape(h*16,w*16);c=claves(a);o=np.zeros((h*64,w*64,4),'u1');n=0
        for y in range(h):
            for x in range(w):
                i=s.I.get(int(c[y,x]))
                if i is not None: o[y*64:y*64+64,x*64:x*64+64]=s.A[i]
                else:
                    n+=c[y,x]>0;v=int(a[y*16,x*16]);o[y*64:y*64+64,x*64:x*64+64]=[v&255,v>>8&255,v>>16&255,255] if not c[y,x] else [255,0,0,255]
        return o,n
if __name__=='__main__':   # mira.py horno salida divisor mapa.mira...
    H=Horno(sys.argv[1]);S=[]
    for q in sys.argv[4:]:
        m,k=q.split('.');o,n=H.mapa(int(m,16),int(k));print(q,o.shape,'sin',n);a=o[...,3:]/255;bg=np.array([90,160,220]);i=Image.fromarray((o[...,:3]*a+bg*(1-a)).astype('u1'));S.append(i.reduce(int(sys.argv[3])))
    W=sum(i.width for i in S);r=Image.new('RGB',(W,max(i.height for i in S)));x=0
    for i in S: r.paste(i,(x,0));x+=i.width
    r.save(sys.argv[2])
