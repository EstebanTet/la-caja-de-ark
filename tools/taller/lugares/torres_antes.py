from ven import *
import ven,sys
N={};V_=A
for g in ('t2','t3','t4','ab','se'): N.update(pickle.load(open('../torre2/z-%s.pkl'%g,'rb')))
class AA:
    def __getitem__(s,i): v=int(K[i]);return N[v] if v in N else V_[i]
def par(m,x,y,w=12,h=9):
    L=todo(m);ven.A=V_;a=pinta(L,x,y,w,h)[1];ven.A=AA();b=pinta(L,x,y,w,h)[1];return a,b
def hoja(S,f):
    im=Image.new('RGB',(1544,580*len(S)))
    for i,s in enumerate(S):
        for j,p in enumerate(par(*s)): im.paste(Image.fromarray(p),(j*774,i*580))
    im.save('../torre2/%s.png'%f)
if __name__=='__main__':
    hoja([(0x109,13,1),(0x108,15,23),(0x10a,18,19)],'a2');hoja([(0x10f,11,3),(0x110,7,31),(0x112,20,3)],'a3');hoja([(0x116,12,25),(0x118,12,24),(0x119,5,17)],'a4');hoja([(0x190,1,20),(0x19e,20,0),(0x2d2,10,30)],'ab');hoja([(0x171,22,25),(0x171,2,48),(0x171,40,10)],'as')
