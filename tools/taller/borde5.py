import pickle,numpy as np,collections
from PIL import Image,ImageDraw
from scipy import ndimage as nd
Z={}
for k in range(3): Z.update(pickle.load(open('planos/%d.pkl'%k,'rb')))
R={}
for m,(q,extra) in sorted(Z.items()):
    A=np.asarray(Image.open('planos/%03x.png'%m));h,w=A.shape[0]//16,A.shape[1]//16
    B=A[:h*16,:w*16].reshape(h,16,w,16,3).transpose(0,2,1,3,4).reshape(h,w,-1)
    ids={};G=np.array([[ids.setdefault(B[y,x].tobytes(),len(ids)) for x in range(w)] for y in range(h)])
    ring=np.concatenate([G[0],G[-2],G[:,0],G[:,-1],G[1],G[-1]]);c=collections.Counter(ring.tolist())
    S=[i for i,n in c.items() if n>=.06*len(ring)]
    F=np.isin(G,S);L,n=nd.label(F);edge=set(np.concatenate([L[0],L[-1],L[:,0],L[:,-1]]))-{0};V=np.isin(L,list(edge))&F
    C=~V;L,n=nd.label(C,np.ones((3,3)))
    if n==0: continue
    sz=nd.sum(C,L,range(1,n+1));sl=nd.find_objects(L);big=sz.max();keep=[i for i in range(n) if sz[i]>=max(12,.04*big) and not (sl[i][0].stop-sl[i][0].start==1)]
    if not keep: continue
    x0=min(sl[i][1].start for i in keep);x1=max(sl[i][1].stop for i in keep);y0=min(sl[i][0].start for i in keep);y1=max(sl[i][0].stop for i in keep)
    R[m]=(q,extra,q[0]+x0*16,q[1]+y0*16,q[0]+x1*16,q[1]+y1*16,V.mean())
T={m:r for m,r in R.items() if max(r[2]-r[0][0],r[0][2]-r[4],r[3]-r[0][1],r[0][3]-r[5])>=16}
print(len(R),len(T));pickle.dump(R,open('borde5.pkl','wb'))
L=sorted(T);K=60
for p in range(0,len(L),K):
    I=Image.new('RGB',(2000,1260));d=ImageDraw.Draw(I)
    for i,m in enumerate(L[p:p+K]):
        q,e,x0,y0,x1,y1,v=T[m];a=Image.open('planos/%03x.png'%m);s=min(196/a.width,200/a.height);a=a.resize((int(a.width*s),int(a.height*s)));X,Y=i%10*200,i//10*210
        I.paste(a,(X,Y));d.rectangle([X+(x0-q[0])*s,Y+(y0-q[1])*s,X+(x1-q[0])*s-1,Y+(y1-q[1])*s-1],outline='red',width=2);d.text((X+2,Y+198),'%x'%m,fill='yellow')
    I.save('b5_%d.png'%(p//K))
