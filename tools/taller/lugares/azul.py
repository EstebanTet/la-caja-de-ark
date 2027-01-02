import numpy as np,pickle
from PIL import Image,ImageDraw
from mira import claves,C
K,F=pickle.load(open('fin11.pkl','rb'));I={int(k):i for i,k in enumerate(K)};A=np.load('fin11.npy',mmap_mode='r');T={}
for m in range(0x100,0x127):
    if m not in C: continue
    w,h=C[m][:2]
    for l in(0,1):
        try:a=np.fromfile('visn/%03X.%d'%(m,l),'<u4').reshape(h*16,w*16)
        except Exception: continue
        k=claves(a);rgb=np.stack([a>>s&255 for s in(0,8,16)],-1).astype(float)
        for c in np.unique(k):
            if not c or int(c) not in I: continue
            y,x=np.argwhere(k==c)[0];b=rgb[y*16:y*16+16,x*16:x*16+16];az=(b[...,2]>b[...,0]*1.35+12)&(b[...,2]>=b[...,1]*1.02)
            if az.mean()>.3: T.setdefault(int(c),[]).append((m,l,int(x),int(y),int((k==c).sum())))
print(len(T));pickle.dump(T,open('azul.pkl','wb'));L=sorted(T,key=lambda c:(T[c][0][0],-T[c][0][4]))
S=Image.new('RGB',(1800,104*-(-len(L)//11)),(60,0,0));d=ImageDraw.Draw(S)
for n,c in enumerate(L):
    m,l,x,y,q=T[c][0];w,h=C[m][:2];a=np.fromfile('visn/%03X.%d'%(m,l),'<u4').reshape(h*16,w*16)[y*16:y*16+16,x*16:x*16+16]
    im=Image.fromarray(np.stack([a&255,a>>8&255,a>>16&255],-1).astype('u1')).resize((78,78),0);X,Y=n%11*163,n//11*104;S.paste(im,(X,Y));S.paste(Image.fromarray(np.asarray(A[I[c]])[...,:3]).resize((78,78)),(X+80,Y));d.text((X,Y+80),'%x.%d %d'%(m,l,q),fill=(255,255,0))
S.save('q.png')
