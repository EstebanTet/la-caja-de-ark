import numpy as np
from scipy.ndimage import gaussian_filter as G,convolve,sobel
def suave(im,r=5,q=8,vueltas=1):
    # Kuwahara generalizado: cada punto, la media de los sectores más lisos de su alrededor; junta los escalones en manchas de pincel
    im=im.astype(np.float32)
    y,x=np.mgrid[-r:r+1,-r:r+1];a=np.arctan2(y,x);d=np.hypot(x,y);g=np.exp(-d*d/(2*(r*.5)**2))*(d<=r+.2);S=[]
    for k in range(8):
        c=np.cos(a-k*np.pi/4);w=g*np.clip(c,0,1)**2*(d>0)+g*(d==0)*.6;S.append((w/w.sum()).astype(np.float32))
    from scipy.signal import fftconvolve
    for _ in range(vueltas):
        p=np.pad(im,((r,r),(r,r),(0,0)),'reflect');num=0;den=0
        for w in S:
            m=np.stack([fftconvolve(p[...,t],w[::-1,::-1],'valid') for t in range(3)],-1);v=sum(fftconvolve(p[...,t]**2,w[::-1,::-1],'valid')-m[...,t]**2 for t in range(3)).clip(0)
            k=1/(1+(v/60))**(q/2);num=num+m*k[...,None];den=den+k
        im=(num/den[...,None]).astype(np.float32)
    return im
def nitido(im,s=1.2,a=.7): return (im+(im-np.stack([G(im[...,t],s) for t in range(3)],-1))*a).clip(0,255)
if __name__=='__main__':
    from PIL import Image
    i=np.asarray(Image.open('q2.png').convert('RGB'))[:,512:990];R=Image.new('RGB',(478*3,768))
    V=[i,nitido(suave(i,4)),nitido(suave(i,6)),nitido(suave(i,4,8,2)),nitido(suave(i,6,8,2))]
    for n,v in enumerate(V): R.paste(Image.fromarray(v.astype('u1')),(n%3*478,n//3*384))
    R.save('q.png')
