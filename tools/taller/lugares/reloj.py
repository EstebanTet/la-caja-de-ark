import sys;PA=int(sys.argv[1])
import sys;sys.argv=sys.argv[:1]
from plano import *
sys.path.insert(0,'../lugares');aq=os.getcwd();os.chdir('../lugares');from mira import claves;K,_=pickle.load(open('fin5.pkl','rb')) if 'pickle' in globals() else __import__('pickle').load(open('fin5.pkl','rb'));TT=np.fromfile('tiempos2.bin','<u4').reshape(-1,263);os.chdir(aq);KS=set(K);con={int(t[6]) for t in TT}
import pickle

MM=sorted({0x101,0x102,0x103,0x104,0x108}|set(range(0x116,0x11A))|set(range(0x1D8,0x1E8))|set(range(0x41F,0x434)));out={}
for m in [x for x in MM if x in meta][PA::4]:
    try: go(e,m,*meta[m],200)
    except Exception: continue
    if u(e,0x47e)!=m: print('no',hex(m));continue
    S=[];bl={}
    for i in range(28):
        c.orden(O);q=(s(0x874),s(0x876),s(0x878),s(0x87a));ram=bytes(e.ram[:0x20000]);vram=C.string_at(c.dsnes_vram(),65536);g=np.frombuffer(C.string_at(c.dsnes_cgram(),256),'<u2').astype('u4');x=lambda v:(v<<3|v>>2)
        pal=x(g&31)|x(g>>5&31)<<8|x(g>>10&31)<<16;sw=e.ram[0x86a]>>7&1
        a,_=capa(ram,vram,None,1,O[9-sw],q);b,_=capa(ram,vram,None,0,O[8+sw],q);a=np.where(a<0,b[:a.shape[0],:a.shape[1]],a);a=a[:a.shape[0]//16*16,:a.shape[1]//16*16];im=np.where(a<0,0,pal[np.maximum(a,0)]).astype('<u4');k=claves(im);S.append(k)
        for y,z in zip(*np.where(k!=S[0])):
            for w in (k,):
                if int(w[y,z]) not in bl: bl[int(w[y,z])]=im[y*16:y*16+16,z*16:z*16+16].copy()
        if i: 
            for y,z in zip(*np.where(k!=S[0])):
                if int(S[0][y,z]) not in bl: bl[int(S[0][y,z])]=im0[y*16:y*16+16,z*16:z*16+16].copy()
        else: im0=im
        e.run(1)
    S=np.stack(S);mv=(S!=S[0]).any(0);f=[h for h in bl if h not in con];out[m]=(S,bl);print(hex(m),'mueve',int(mv.sum()),'en K',sum(h in KS for h in bl),'de',len(bl),'sin lista',sum(h in KS for h in f),flush=True)
pickle.dump(out,open('../lugares/reloj%d.pkl'%PA,'wb'))
