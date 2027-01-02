# sombra.py <entrada> <salida>: donde el juego tiene una sombra lisa, lisa; y lo que quedó sin pintar, lo del juego ampliado
import numpy as np,pickle,sys
from scipy import ndimage as nd
from mira import claves,C
ent=sys.argv[1];K,F=pickle.load(open(ent+'.pkl','rb'));A=np.load(ent+'.npy');I={int(k):i for i,k in enumerate(K)}
O={};M={}
for m in sorted(C):
    w,h=C[m][:2]
    for l in(0,1):
        try:a=np.fromfile('visn/%03X.%d'%(m,l),'<u4').reshape(h*16,w*16)
        except Exception: continue
        k=claves(a)
        for y,x in zip(*np.nonzero(k)):
            c=int(k[y,x])
            if c in I and c not in O: O[c]=a[y*16:y*16+16,x*16:x*16+16].copy();M[c]=(m,l,int(x),int(y))
print('bloques',len(O),'de',len(K));N={};lista=[]
for c,a in O.items():
    i=I[c];rgb=np.stack([a>>s&255 for s in(0,8,16)],-1).astype(float);op=a>>24>0;t=A[i].astype(float)
    hi=np.stack([nd.maximum_filter(rgb[...,s],5,mode='nearest') for s in range(3)],-1);lo=np.stack([nd.minimum_filter(rgb[...,s],5,mode='nearest') for s in range(3)],-1)
    liso=((hi-lo).max(-1)<=12)&(rgb.max(-1)<48)&op
    hueco=op&(t[...,3].reshape(16,4,16,4).mean((1,3))<40)
    if liso.any():
        b=t[...,:3].reshape(16,4,16,4,3);dif=np.abs(b-rgb[:,None,:,None]).max(-1).mean((1,3));mal=liso&(dif>10)
        if mal.sum()>=6:
            s=nd.gaussian_filter(np.repeat(np.repeat(liso,4,0),4,1).astype(float),1.2,mode='nearest');s=np.clip((s-.35)/.5,0,1)[...,None]
            col=np.repeat(np.repeat(rgb,4,0),4,1);t[...,:3]=t[...,:3]*(1-s)+col*s;t[...,3]=np.maximum(t[...,3],s[...,0]*255);N[c]=('liso',int(mal.sum()),float(dif[mal].mean()))
    if hueco.sum()>=24:
        col=nd.zoom(rgb,(4,4,1),order=1,mode='nearest',grid_mode=True);s=np.repeat(np.repeat(hueco,4,0),4,1)[...,None];t[...,:3]=np.where(s,col,t[...,:3]);t[...,3]=np.where(s[...,0],255,t[...,3]);N[c]=('hueco',int(hueco.sum()),0)
    if c in N: A[i]=t.round().clip(0,255).astype('u1')
from collections import Counter
print(Counter(v[0] for v in N.values()),Counter(M[c][0] for c in N).most_common(60))
if len(sys.argv)>2: np.save(sys.argv[2]+'.npy',A);pickle.dump((K,F),open(sys.argv[2]+'.pkl','wb'))
pickle.dump((N,M),open('sombra.pkl','wb'))
