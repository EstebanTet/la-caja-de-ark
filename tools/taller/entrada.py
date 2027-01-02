# lo de la lámina 07 que va en la hoja de la gente: el brazo del tendero y el caballero de la entrada de las torres
import sys,struct,numpy as np
sys.path.insert(0,__file__.rsplit('/',1)[0])
from PIL import Image,ImageDraw
from scipy import ndimage as nd
import atlasg,tienda as T
from gbin import *
W=T.W;M=3;AP=np.array
def limpia(c):   # fuera el magenta; premultiplicado
    c=c.astype(float);r,g,b=c[...,0],c[...,1],c[...,2];mg=np.clip((np.minimum(r,b)-g-25)/150,0,1);al=1-nd.grey_dilation(mg,(3,3))*(mg>.02);al=np.where(mg>.6,0,al)
    k=np.minimum(r,b)-g;c=c.copy();c[...,0]-=np.where((mg>.02)&(mg<1),np.maximum(k,0)*.9,0);c[...,2]-=np.where((mg>.02)&(mg<1),np.maximum(k,0)*.9,0);return np.dstack([c.clip(0,255)*al[...,None],al*255])
def baja(p,w,h): return np.stack([np.asarray(Image.fromarray(p[...,i].astype(np.float32),'F').resize((w,h),Image.BOX if p.shape[0]>h*2 else 3)) for i in range(4)],-1).clip(0,255)
S=np.asarray(Image.open(W+'ultimas-hechas/59.jpg').convert('RGB'))
def postura(n):
    x0=[578,1010,1441][n];q=S[1368:1945,x0-12:x0+366];v=(q.min(-1)<215);ys=np.nonzero(v.mean(1)>.8)[0];xs=np.nonzero(v.mean(0)>.8)[0];q=q[ys[0]+2:ys[-1]-1,xs[0]+2:xs[-1]-1];print('postura',n,q.shape)
    z=np.zeros(((32+2*M)*4,(20+2*M)*4,4),np.float32);z[12:140,12:92]=baja(limpia(q),80,128);return z
def forma(pts,bl=1.3,K=4):
    m=Image.new('L',(104*K,152*K));ImageDraw.Draw(m).polygon([((x+M)*4*K,(y+M)*4*K) for x,y in pts],fill=255);return nd.gaussian_filter(np.asarray(m.resize((104,152),Image.BOX)).astype(float)/255,bl)[...,None]
def tendero():
    n0=T.pieza('mercader');P=[postura(i) for i in range(3)]
    pes=T.pieza('pesas');l,n=nd.label(pes[...,3]>60);L=[]
    for j in range(1,n+1):
        ys,xs=np.where(l==j)
        if len(ys)>40: q=pes*nd.binary_dilation(l==j,iterations=2)[...,None];L.append(q[max(ys.min()-2,0):ys.max()+3,max(xs.min()-2,0):xs.max()+3])
    p0=min(L,key=lambda p:p.shape[0]);p0=np.stack([np.asarray(Image.fromarray(p0[...,i],'F').resize((21,27),3)) for i in range(4)],-1).clip(0,255)
    pecho=forma([(11.2,12.6),(13.6,12.2),(16.9,13.2),(18.2,16),(17.8,21),(16.6,24.3),(14.6,24.6),(13.4,22),(11.0,21.6),(10.6,16)],1.6)
    def brazo(n,pts,dy=0,pesa=None):
        z=n0.copy();a=z[...,3:]/255;z=z*(1-pecho)+np.dstack([np.ones((152,104,3))*AP((20,21,24.))*a,z[...,3:]])*pecho
        m=forma(pts,.9);q=P[n]*m;q=nd.shift(q,(dy*4,0,0),order=1)
        if pesa: T.sobre(z,p0,(pesa[0]+M)*4-p0.shape[1]/2,(pesa[1]+M)*4-p0.shape[0])
        som=nd.gaussian_filter(q[...,3:],(2.5,2.5,0))/255*.5*(a>.9);z[...,:3]*=1-som
        T.sobre(z,q,0,0);return z
    A=[(12.4,9.3),(15.6,9.2),(17.9,11.0),(18.5,16),(18.2,20.2),(16.2,21.9),(14.2,20.2),(12.2,13.5)];B=[(11.6,9.0),(15.6,9.2),(17.9,11.0),(18.5,16),(18.2,20.2),(16.2,21.9),(14.2,20.2),(12.2,13.5)]
    q3=P[2][...,:3];w=(q3.min(-1)>75)&(q3.max(-1)-q3.min(-1)<45)&(np.arange(104)<(12.6+M)*4);P[2]*=1-nd.gaussian_filter(nd.binary_dilation(w,iterations=1).astype(float),.5)[...,None].clip(0,1)
    D=[(16.7,9.9),(17.9,9.5),(18.0,7.4),(19.9,7.2),(19.9,12),(19.4,17),(16.6,19.9),(14.4,16.6),(13.9,12.2),(14.6,10.9)]
    C=[(16.1,7.6),(19.6,7.4),(19.9,12),(19.4,17),(16.6,19.9),(14.4,16.6),(13.9,12.2),(14.2,10.6),(16.4,10.9)]
    return {341:brazo(0,A,0,(12.2,12.4)),335:brazo(1,C,0,(16.0,11.0)),342:brazo(2,B),343:brazo(2,B,3),345:brazo(1,D)}
def pon(i,o):    # en su sitio de la hoja
    k,x,y,w,h,l,t=fig[i][:7];a=hoja(k);a[y:y+h,x:x+w]=o[:h,:w];return k
def caballero():
    c=np.asarray(Image.open(W+'ultimas-hechas/63.jpg').convert('RGB'));h,w=c.shape[:2];k=h/168;q=c[round(4*k):round(164*k),round(8*w/80):round(72*w/80)];print('caballero',c.shape,q.shape)
    p=baja(limpia(q),256,640);a=p[...,3:]/255;u=np.where(a>0,p[...,:3]/np.maximum(a,1e-3),0).clip(0,255);return u,a
def puente():     # el del dibujo del juego, con las tablas y el herraje de la lámina
    f=fig[32];v=hoja(f[0])[f[2]:f[2]+f[4],f[1]:f[1]+f[3]].astype(float);va=v[...,3:]/255
    q=limpia(S[1382:1925,34:528]);a=q[...,3]>128;ys=np.nonzero(a.sum(1)>2)[0];xs=np.nonzero(a.sum(0)>2)[0];q=q[ys[0]:ys[-1]+1,xs[0]:xs[-1]+1];b=np.nonzero(va[...,0]>.5);p=np.zeros((f[4],f[3],4));y0,y1,x0,x1=b[0].min(),b[0].max()+1,b[1].min(),b[1].max()+1
    p[y0:y1,x0:x1]=baja(q,x1-x0,y1-y0);a=p[...,3:]/255;u=np.where(a>0,p[...,:3]/np.maximum(a,1e-3),0);lisa=nd.gaussian_filter(u,(0,2.6,0));z=np.clip((np.arange(f[4])-182)/6,0,1)[:,None,None]*np.clip((205-np.arange(f[4]))/5,0,1)[:,None,None]*0
    u=u*(1-z)+lisa*z;lz=u.mean(-1,keepdims=True);frio=np.concatenate([lz*.62,lz*.84,lz*1.12],-1);sat=(u.max(-1)-u.min(-1))[...,None];g=np.clip((45-sat)/30,0,1);u=u*(1-g)+frio*g
    m=(a[...,0]>.9)&(va[...,0]>.9);k=v[...,:3][m].mean(0)/u[m].mean(0);print('puente',q.shape,(y0,y1,x0,x1),k);u=(u*(k.mean()*.5+k*.5)).clip(0,255)
    return v,np.dstack([u,a*255])
if __name__=='__main__':
    V=Image.new('RGB',(1800,520),(96,140,72));X=0;t=tendero()
    for i,z in t.items():
        k,x,y,w,h,l,tt=fig[i][:7];z=z[12+tt:12+tt+h,12+l:12+l+w];al=z[...,3:];c=np.where(al>0,z[...,:3]/np.maximum(al,1)*255,0);o=np.dstack([c,al]).round().clip(0,255).astype('u1');pon(i,o)
        im=Image.fromarray(o).resize((w*4,h*4),3);V.paste(im,(X,0),im);X+=330
    k,x,y,w,h,l,tt=fig[0][:7];v=hoja(k)[y:y+h,x:x+w].copy().astype(float);u,a=caballero();va=v[...,3:]/255
    # la misma luz que tenía la estatua: la del juego de día
    g=lambda z,m:(z*m).sum((0,1))/m.sum();m=(a>.9)&(va[:640]>.9);f=1/.72;n=255*(u/255)**f;r=g(v[:640,:,:3],m)/g(n,m);print('gama y ganancia',f,r);n=(n*r.mean()).clip(0,255)
    b=nd.gaussian_filter(n,(1.9,1.9,0));z=np.clip((26-nd.gaussian_filter(np.abs(n-b).max(-1),1.5))/12,0,1)*np.clip((np.arange(640)-318)/12,0,1)[:,None];n=n*(1-z[...,None])+b*z[...,None]   # el pedestal, sin tramado
    o=v.copy();e=np.clip((640-np.arange(640))/40,0,1)[:,None,None];o[:640]=np.dstack([n,a*255])*e+v[:640]*(1-e);pon(0,o.round().clip(0,255).astype('u1'))
    V=Image.new('RGB',(1800,900),(96,140,72))
    for j,i in enumerate((v,o)): i=Image.fromarray(i.round().clip(0,255).astype('u1')).resize((327,900),3);V.paste(i,(j*340,0),i)
    X=700
    for i in t:
        k,x,y,w,h,l,tt=fig[i][:7];im=Image.fromarray(hoja(k)[y:y+h,x:x+w]).resize((w*25//10,h*25//10),3);V.paste(im,(X,20),im);X+=210
    v,u=puente();pon(32,u.round().clip(0,255).astype('u1'))
    for j,i in enumerate((v,u)): i=Image.fromarray(i.round().clip(0,255).astype('u1')).resize((480,480),3);V.paste(i,(720+j*500,400),i)
    V.save(W+'q.png')
    if 'pon' in sys.argv:
        for k in {fig[i][0] for i in list(t)+[0]}: Image.fromarray(hoja(k)).save(G+'gente-%d.webp'%k,quality=90,method=5,alpha_quality=92,exact=False)
