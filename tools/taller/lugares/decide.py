import pickle,numpy as np,collections
C={int(l.split()[0],16):[int(x) for x in l.split()[1:]] for l in open('capas.txt')}
F=pickle.load(open('fotos.pkl','rb'));A={m:[o] for m,o in F.items()}
for k in range(4):
    for m,v in pickle.load(open('otra-%d.pkl'%k,'rb')).items(): A.setdefault(m,[]);A[m]+=[o for o in v if o['ok']]
Q={};D={}
for m in C:
    w,h,w2,h2=C[m];raw=[np.fromfile('vis/%03X.%d'%(m,k),'<u4').reshape(h*16,w*16) for k in (0,1)];L=[np.stack([a>>s&255 for s in (0,8,16)],-1).astype(int) for a in raw];hole=raw[0]>>24==0;dif=(L[0]!=L[1]).any(-1)
    if not w2 or not dif.any(): Q[m]=1;continue
    V=[]
    for o in A.get(m,[]):
        x1,y1=o['scroll'][:2];f=o['foto'][...,:3].astype(int);ox=(f.shape[1]-256)//2;best=None
        for dy in (0,1,2):
          for dx in (-8,0,8):
            ys=np.arange(224)+y1+dy;xs=np.arange(f.shape[1])+x1-ox+dx;iy=(ys>=0)&(ys<h*16);ix=(xs>=0)&(xs<w*16)
            if not iy.any() or not ix.any(): continue
            p=[a[ys[iy]][:,xs[ix]] for a in L];q=f[iy][:,ix];d=dif[ys[iy]][:,xs[ix]];H=hole[ys[iy]][:,xs[ix]];s=~d&~H&p[0].any(-1)
            if s.sum()<500: continue
            g=np.minimum(q[s].sum(0)/np.maximum(p[0][s].sum(0),1),1.3);ok=(abs(q-p[0]*g).sum(-1)<45)[s].mean();l1=abs(q-p[1]*g).sum(-1)<45;l0=~H&((abs(q-p[0]*g).sum(-1)<45)|((q+8>=p[0]*g).all(-1)&~l1));l0|=H&~l1
            if best is None or ok>best[0]: best=(ok,(l0&d).sum(),(l1&d).sum(),d.sum())
        if best and best[0]>.4 and best[3]>100: V.append((best[1]-best[2])/best[3])
    D[m]=V;s=sum(V);s=s/max(1,len(V));Q[m]=2 if V and s<-.6 and max(V)<0 else 1 if (w2<w or h2<h) or (V and s>.6 and min(V)>0) else 3
pickle.dump(Q,open('mira3.pkl','wb'));print(collections.Counter(Q.values()));print({n:' '.join('%03X'%m for m in Q if Q[m]==n) for n in (3,)})
print({'%03X'%m:(Q.get(m),[round(float(v),2) for v in D.get(m,[])]) for m in (0xb4,0xa3,0xa4,0x1a5,0x7b,0x146,0x170,0x182,0x1d5,0x471)})
