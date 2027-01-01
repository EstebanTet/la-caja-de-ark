# puntadas2.py: fuera las puntadas blancas de la fachada de las torres
from puntadas import *
P=pickle.load(open('puntos.pkl','rb'));A=np.load('fin4.npy',mmap_mode='r+');n=0
for m in (0x100,0x107,0x10E,0x115):
    for k in (0,1):
        w,h,_,_=C[m]
        for z in np.unique(claves(np.fromfile('vis/%03X.%d'%(m,k),'<u4').reshape(h*16,w*16))).tolist():
            if z not in P or z not in I or P[z][0] not in (0x100,0x107,0x10E,0x115,0x22,0x23,0x24,0x25): continue
            b=np.array(A[I[z]]);_,c,L,tope=quita(b,P[z][1]);p=P[z][1];cf=np.stack([p[2:-2,2:-2]>>s&255 for s in (0,8,16)],-1).astype(float)
            gris=c.min(-1)/np.maximum(c.max(-1),1);r=cf.reshape(-1,3);r=r[lum(r)>40]
            if not len(r) or np.median(r[:,0]-r[:,2])<8: continue        # solo la piedra parda: la escalera y las cadenas, como están
            f=uniform_filter(c,(7,7,1),mode='nearest');v=np.clip((L-lum(f)-10)/14,0,1)*np.clip((gris-.62)/.12,0,1)   # lo blanquecino y suelto
            v=np.maximum(uniform_filter(v,3,mode='nearest')*1.6,v).clip(0,1)
            if v.max()<.3: continue
            g=uniform_filter(c*(1-v[...,None]),(9,9,1),mode='nearest')/np.maximum(uniform_filter(1-v,9,mode='nearest'),.05)[...,None]
            b[...,:3]=(c*(1-v[...,None])+g*v[...,None]*1.08).clip(0,255);A[I[z]]=b;n+=1
print(n)
