# empaca.py <horno> <salida> <calidad>: los bloques en ficheros de 16x16 y lugares.bin
import sys,pickle,struct,os,numpy as np
from multiprocessing import Pool
from PIL import Image
Hn,out,q=sys.argv[1],sys.argv[2],int(sys.argv[3])
K,F=pickle.load(open(Hn+'.pkl','rb'));A=np.load(Hn+'.npy',mmap_mode='r');I={k:i for i,k in enumerate(K)};Q=pickle.load(open('mira3.pkl','rb'))
from mira import claves,C
def usa(m):
    w,h,_,_=C[m];l=Q.get(m,3);s=[]
    for k in (1,0):
        if l>>k&1: s+=np.unique(claves(np.fromfile('vis/%03X.%d'%(m,k),'<u4').reshape(h*16,w*16))).tolist()
    return m,l,[x for x in dict.fromkeys(s) if x in I]
def guarda(a):
    n,ids=a;im=np.zeros((1152,1152,4),'u1')
    for j,i in enumerate(ids): im[j//16*72:j//16*72+72,j%16*72:j%16*72+72]=np.pad(A[i],((4,4),(4,4),(0,0)),'edge')
    Image.fromarray(im if (im[...,3]<255).any() else im[...,:3]).save('%s/%03d.webp'%(out,n),'webp',quality=q,method=5,alpha_quality=80)
if __name__=='__main__':
    os.makedirs(out,exist_ok=True)
    for f in os.listdir(out): os.remove(out+'/'+f)
    ex={}
    for k in range(4):
        for l in open('h/%d.mapas'%k): p=l.split();ex[int(p[0],16)]=[int(x) for x in p[1:] if int(x) in I]
    for l in open('h/cofres.mapas'): p=l.split();m=int(p[0],16);ex[m]=list(dict.fromkeys(ex.get(m,[])+[int(x) for x in p[1:]]))
    with Pool(4) as p:
        U={m:(l,s) for m,l,s in p.map(usa,sorted(C),8)}
        S={m:set(U[m][1])|set(ex.get(m,[])) for m in U};order=[];done=set();left=set(S);cur=max(S,key=lambda m:len(S[m]))
        while left:                       # después de un lugar, el que más comparte con él
            left.discard(cur);order+=[x for x in U[cur][1]+ex.get(cur,[]) if x not in done and not done.add(x)];a=S[cur]
            if left: cur=max(left,key=lambda m:(len(a&S[m])/(len(a|S[m])+1),-m))
        rest=[k for k in K if k not in done];print('bloques',len(order),'sueltos',len(rest));order+=rest;P={k:i for i,k in enumerate(order)}
        p.map(guarda,[(n,[I[k] for k in order[n*256:n*256+256]]) for n in range((len(order)+255)//256)],1)
    from giros import giros
    G=giros()
    b=struct.pack('<II',len(order),len(U))+np.array(order,'<u4').tobytes()
    for m in sorted(U): e=[x for x in ex.get(m,[]) if x not in set(U[m][1])];b+=struct.pack('<II8II%dI'%len(e),m,U[m][0],*[sum(G[m][i*16+j]<<2*j for j in range(16)) for i in range(8)],len(e),*e)
    open(out+'/lugares.bin','wb').write(b)
    n=[len({P[x]//256 for x in S[m]}) for m in S];z=[len(S[m]) for m in S];t=sum(os.path.getsize(out+'/'+f) for f in os.listdir(out))
    print('%.1f MB, %d ficheros; por lugar: %.1f ficheros (más %d), más bloques %d'%(t/1e6,len(os.listdir(out))-1,np.mean(n),max(n),max(z)))
