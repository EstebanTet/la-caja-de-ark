# cenefa.py <entrada> <salida>: la cenefa rosa de los muros de la segunda torre, entera
import numpy as np,pickle,sys,subprocess,os
from scipy import ndimage as nd
from mira import claves,C
ent,sal=sys.argv[1:3];K,F=pickle.load(open(ent+'.pkl','rb'));A=np.load(ent+'.npy');I={int(k):i for i,k in enumerate(K)};ya=set()
def red(a):
    h,w=a.shape[:2];open('_r','wb').write(np.array([w,h],'<i4').tobytes()+np.dstack([a.astype('u1'),np.full((h,w),255,'u1')]).tobytes());subprocess.check_call(['./agr','_r','_ro']);o=np.fromfile('_ro','u1').reshape(h*4,w*4,4)[...,:3].astype(float);os.remove('_r');os.remove('_ro');return o
for m in range(0x108,0x10d):
    w,h=C[m][:2]
    for l in(1,0):
        a=np.fromfile('visn/%03X.%d'%(m,l),'<u4').reshape(h*16,w*16);k=claves(a);rgb=np.stack([a>>s&255 for s in(0,8,16)],-1).astype(int);r,g,b=rgb[...,0],rgb[...,1],rgb[...,2]
        cl=(r>195)&(np.abs(g-b)<14)&(r-g>28)&(r-g<80)&(g>125);md=(r>88)&(r<135)&(np.abs(g-b)<16)&(r-g>22)&(r-g<60);pd=(np.abs(rgb-rgb[:1,:1]).max(-1)<0)
        M=cl|(md&nd.binary_dilation(cl,np.ones((3,3)),iterations=2));e=None
        n=cl.reshape(h,16,w,16).sum((1,3))
        for y,x in zip(*np.nonzero(n>5)):
            c=int(k[y,x])
            if c not in I or c in ya: continue
            # solo la cenefa: el resto del bloque es red oscura, no suelo ni estatua
            if (rgb[y*16:y*16+16,x*16:x*16+16].max(-1)>140).sum()>cl[y*16:y*16+16,x*16:x*16+16].sum()+6: continue
            if e is None: e=red(rgb);f=nd.gaussian_filter(M.repeat(4,0).repeat(4,1).astype(float),1.5)
            ya.add(c);s=slice(y*64,y*64+64),slice(x*64,x*64+64);t=nd.gaussian_filter(e[max(0,y*64-8):y*64+72,max(0,x*64-8):x*64+72],(.9,.9,0));t=t[8 if y else 0:,8 if x else 0:][:64,:64];q=np.clip((f[s]-.12)/.3,0,1)[...,None]
            # alrededor de la cenefa, lo del retocado que era cenefa rota se va
            i=I[c];o=A[i,...,:3].astype(float);rota=(o[...,0]>105)&(o[...,0]-o[...,1]>12);lejos=nd.gaussian_filter(nd.binary_dilation(rota,iterations=2).astype(float),1)*np.clip(nd.gaussian_filter(M.repeat(4,0).repeat(4,1)[s].astype(float),5,mode='nearest')*6,0,1);q=np.maximum(q,lejos[...,None])
            A[i,...,:3]=(o*(1-q)+t*q).round().clip(0,255).astype('u1')
print('cenefa',len(ya));np.save(sal+'.npy',A);pickle.dump((K,F),open(sal+'.pkl','wb'))
