import sys,os,pickle
os.chdir(os.environ['TALLER']+'/anim');sys.path.insert(0,'.')
from anda import *
L='../lugares/';k=int(sys.argv[1]);Q=pickle.load(open(L+'mira2.pkl','rb'));C_={int(l.split()[0],16):[int(x) for x in l.split()[1:]] for l in open(L+'capas.txt')};e,c=on();R={}
from scipy.ndimage import uniform_filter
for m in sorted(m for m in Q if Q[m]==3)[k::4]:
    w,h,_,_=C_[m];a=[np.fromfile(L+'vis/%03X.%d'%(m,i),'<u4').reshape(h*16,w*16)&0xffffff for i in (0,1)];d=(a[0]!=a[1]).reshape(h,16,w,16).mean((1,3));R[m]=[]
    for _ in range(3):
        u_=uniform_filter(d,(13,15),mode='constant');y,x=np.unravel_index(u_.argmax(),u_.shape)
        if u_[y,x]<1e-4: break
        go(e,m,int(x)*16+8,int(y)*16+8,30,'fuera');e.run(80);R[m].append(dict(foto=np.asarray(e.shot()),scroll=(u(e,0x81e),u(e,0x822),0,0),ok=u(e,0x47e)==m));d[max(0,y-7):y+7,max(0,x-8):x+8]=0
pickle.dump(R,open(L+'otra-%d.pkl'%k,'wb'))
