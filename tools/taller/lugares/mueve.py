# qué cambia solo en cada lugar: baldosas y colores
import sys,os,pickle,time
os.chdir(os.environ['TALLER']+'/anim');sys.path.insert(0,'.')
from anda import *
e,c=on();c.dsnes_vram.restype=C.c_void_p;c.dsnes_cgram.restype=C.c_void_p
V=lambda:np.frombuffer(C.string_at(c.dsnes_vram(),32768),'u1').reshape(1024,32).copy()
G=lambda:np.frombuffer(C.string_at(c.dsnes_cgram(),256),'<u2').copy()
S={int(l.split()[0],16):l.split() for l in open('../lugares/fondo.txt')}
def uno(m):
    w,h=int(S[m][2]),int(S[m][3]);go(e,m,w*8,h*8,30,'fuera');e.run(70)
    if u(e,0x47e)!=m: return None
    v=V();g=G();T={};K={};n=c.an_place(m,bytes(e.ram[0x6c0:0x8c0]))
    for t in range(160):
        e.run(1);a=V();b=G()
        for i in np.where((a!=v).any(1))[0]: T.setdefault(int(i),[(0,v[i].tobytes())]).append((t,a[i].tobytes()))
        for i in np.where(b!=g)[0]: K.setdefault(int(i),[(0,int(g[i]))]).append((t,int(b[i])))
        v,g=a,b
    R=e.ram;return dict(tiles=T,colors=K,scroll=tuple(u(e,x) for x in (0x81e,0x822,0x826,0x82a)),vram=v,cg=g,foto=np.asarray(e.shot()))
if __name__=='__main__':
    k,n=int(sys.argv[1]),int(sys.argv[2]);M=[int(l,16) for l in open('../lugares/utiles.txt')][k::n];O={};t0=time.time()
    for m in M:
        try: O[m]=uno(m)
        except Exception as x: O[m]=repr(x)
        if time.time()-t0>float(sys.argv[3]): break
    pickle.dump(O,open('../lugares/mueve-%d.pkl'%k,'wb'));print(k,len(O),'de',len(M),'%.1f s'%(time.time()-t0),sum(v is None for v in O.values()),[v for v in O.values() if isinstance(v,str)][:2])
