# estados.bin: las baldosas de cada lugar según pasa el tiempo, y qué miradas valen
import pickle,struct,os
D={}
for k in range(4): D.update(pickle.load(open('mueve-%d.pkl'%k,'rb')))
T_={m:160 for m in D}
for k in range(4):
    for m,v in pickle.load(open('largo-%d.pkl'%k,'rb')).items():
        if isinstance(v,dict): D[m]=v;T_[m]=600
Q=pickle.load(open('mira3.pkl','rb'));o=open('estados.bin','wb');tot=0
for m in sorted(D):
    d=D[m];S=[]
    if isinstance(d,dict):
        T=d['tiles'];ev=sorted({t for f in T.values() for t,_ in f if t}|{0});seen=set()
        for n,t in enumerate(ev):
            last=(ev[n+1] if n+1<len(ev) else T_[m])-t
            if last<2 and n: continue
            s=[(i,[v for u,v in f if u<=t][-1]) for i,f in T.items()];h=hash(tuple(s))
            if h not in seen: seen.add(h);S.append(s)
        S.append([(i,d['vram'][i].tobytes()) for i in range(1024)])
    o.write(struct.pack('<iii',m,Q.get(m,3),len(S)))
    for s in S:
        o.write(struct.pack('<i',len(s)))
        for i,v in s: o.write(struct.pack('<i',i)+v)
    tot+=len(S)
print('estados',tot)
