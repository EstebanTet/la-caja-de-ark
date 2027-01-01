# de cada lámina redibujada: cada trozo en su sitio, con el tono del original, y cuánto se parece
import json,os,sys,numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter as G, shift as SH, binary_erosion as ER
from concurrent.futures import ProcessPoolExecutor
W=os.environ['TALLER']+'/';U=W+'subidas/'
F={l.split()[0]:int(l.split()[1],16) for l in open(W+'lugares/fondo.txt')}
M={9:'9204fac5',10:'7af64a87',11:'847d205f',12:'96c11bcb',13:'185c97a3',14:'ddb5a848',15:'2514338b',16:'553acd7d',17:'27729d98',18:'792a028a',19:'52b262fe'}
def mapa(m,x,y,w,h):
    a=np.asarray(Image.open(W+'mundo/m/%s.ppm'%m).convert('RGB'));return a[y*16:(y+h)*16,x*16:(x+w)*16]
def g(a): a=G(a,2.);y,x=np.gradient(a);return np.hypot(x,y)
def mueve(a,b,n=12):
    a=a-a.mean();b=b-b.mean();w=np.hanning(a.shape[0])[:,None]*np.hanning(a.shape[1])[None]
    c=np.fft.ifft2(np.fft.fft2(a*w).conj()*np.fft.fft2(b*w)).real;c=np.roll(c,(n,n),(0,1))[:2*n+1,:2*n+1]
    y,x=np.unravel_index(c.argmax(),c.shape);return y-n,x-n
def trozo(o,mal,p):  # o: original suave; mal: puntos sin nada; p: lo pintado, con margen de 12
    h,w=o.shape[:2];L=lambda a:a@np.array([.3,.59,.11])
    dy=dx=0
    if o.std()>6:
        dy,dx=mueve(g(L(o)),g(L(p[12:12+h,12:12+w])))
        if max(abs(dy),abs(dx))>=12: dy=dx=0
    q=p[12+dy:12+dy+h,12+dx:12+dx+w].astype(float)
    v=(~mal).astype(float);s=20
    n=G(v,s)+1e-3;A=np.stack([G(o[...,k]*v,s)/n for k in range(3)],-1);B=np.stack([G(q[...,k]*v,s)/n for k in range(3)],-1)
    f=np.clip((A+6)/(B+6),.6,1.6);r=np.clip(q*f,0,255)
    a,b=G(L(o),4),G(L(r),4);R=[]
    for y in range(0,h,64):
        for x in range(0,w,64):
            c,d=a[y:y+64,x:x+64],b[y:y+64,x:x+64];c=c-c.mean();d=d-d.mean();R.append((c*d).mean()/(c.std()*d.std()+4.) if c.std()>2.5 else 1)
    return r.round().astype('u1'),(int(dy),int(dx)),np.array(R).reshape(h//64,w//64),f.min(),f.max()
def suave(a): return np.asarray(Image.fromarray(a).resize((a.shape[1]*4,a.shape[0]*4),Image.BICUBIC)).astype(float)
def hoja(n):
    out=[]
    if n<100:
        l=json.load(open(W+'mundo/laminas.json'))[n-1];m=l['mapa'];o=mapa(m,l['x'],l['y'],32,32)
        H,Wd=o.shape[0]//16,o.shape[1]//16;p=np.asarray(Image.open(U+M[n]+'-image.jpg').convert('RGB').resize((2048,2048),3))
        T=[(m,l['x']+x,l['y']+y,8,8,x*64,y*64) for y in range(0,H,8) for x in range(0,Wd,8)]
    else:
        J=json.load(open(W+'mundo/nuevas-escenarios.json'))[n-101];p=np.asarray(Image.open(W+'lugares/vuelta/lugares-%02d.jpg'%(n-100)).convert('RGB').resize((2048,2048),3))
        T=[(t['mapa'],t['x'],t['y'],t['w'],t['h'],t['u']*4,t['v']*4) for t in J['trozos']]
    p=np.pad(p,((12,12),(12,12),(0,0)),'edge')
    for i,(m,x,y,w,h,u,v) in enumerate(T):
        o=mapa(m,x,y,w,h);h,w=o.shape[0]//16,o.shape[1]//16
        mal=np.kron((o.astype(int)@np.array([65536,256,1]))==((F[m]&255)<<16|F[m]&0xff00|F[m]>>16),np.ones((4,4)))>0
        r,d,R,a,b=trozo(suave(o),mal,p[v:v+h*64+24,u:u+w*64+24]);Image.fromarray(r).save(W+'lugares/n/%03d-%02d.png'%(n,i),compress_level=1)
        out.append(dict(n=n,i=i,mapa=m,x=x,y=y,w=w,h=h,d=d,r=[[round(float(c),2) for c in e] for e in R],f=(round(a,2),round(b,2)),sin=round(float(mal.mean()),2)))
    return out
if __name__=='__main__':
    L=[int(a) for a in sys.argv[1:]] or list(M)+list(range(101,131))
    with ProcessPoolExecutor(4) as E: R=sum(E.map(hoja,L),[])
    json.dump(R,open(W+'lugares/trozos.json','w'));r=np.concatenate([np.ravel(t['r']) for t in R])
    print(len(R),'trozos; bloques',len(r),'parecido <.5:',(r<.5).sum(),'<.3:',(r<.3).sum());d=np.array([t['d'] for t in R]);print('desvío medio',np.abs(d).mean(0),'>5:',(np.abs(d).max(1)>5).sum())
    for t in sorted(R,key=lambda t:np.mean(t['r']))[:45]: print(t['n'],t['i'],t['mapa'],t['d'],'%.2f'%np.mean(t['r']),t['f'],t['sin'])
