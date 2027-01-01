# qué colores giran en cada lugar, como living.h
import pickle
def giros():
    D={}
    for k in range(4): D.update(pickle.load(open('mueve-%d.pkl'%k,'rb')))
    for k in range(4):
        for m,v in pickle.load(open('largo-%d.pkl'%k,'rb')).items():
            if isinstance(v,dict): D[m]=v
    G={}
    for m,o in D.items():
        T=[0]*128
        if isinstance(o,dict):
            ev={}
            for i,f in o['colors'].items():
                for (a,x),(t,y) in zip(f,f[1:]): ev.setdefault(t,{})[i]=(x,y)
            cur=[int(c) for c in o['cg']]
            for t in sorted(ev,reverse=True):    # hacia atrás: antes de t
                antes=list(cur)
                for i,(x,y) in ev[t].items(): antes[i]=x
                E=ev[t]
                if len(E)<=32:
                    for i in E:
                        a=b=i
                        while a&15 and a-1 in E: a-=1
                        while (b&15)<15 and b+1 in E: b+=1
                        r=sum(cur[k]==antes[k-1] for k in range(a+1,b+1));T[i]=max(T[i],2 if b-a>=5 and r>=b-a else 1)
                cur=antes
        G[m]=T
    for m in (0x100,0x107,0x10E,0x115): G.setdefault(m,[0]*128)   # las fachadas: nada gira
    return G
if __name__=='__main__':
    G=giros();print(sum(any(t) for t in G.values()),'lugares con colores que giran;',sum(2 in t for t in G.values()),'con agua')
