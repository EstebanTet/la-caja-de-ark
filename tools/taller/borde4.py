import sys;k,n=int(sys.argv[1]),int(sys.argv[2]);sys.argv=sys.argv[:1]
from negro2 import A as TT
import plano as P, numpy as np, collections, pickle
from PIL import Image
out={}
for m in sorted(int(x[0],16) for x in TT if x[3]-x[1]>=342 and x[0] not in('0x2','0x3'))[k::n]:
    try:
        A,q=P.plano(m)
        if P.u(P.e,0x47e)!=m: continue
        Image.fromarray(A).save('planos/%03x.png'%m);out[m]=(q,P.u(P.e,0x866))
    except Exception as x: print(hex(m),repr(x))
pickle.dump(out,open('planos/%d.pkl'%k,'wb'))
