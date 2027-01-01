# el mercader y la balanza, con los dibujos de objetos-02: una postura pintada, y las demás salen de ella
import pickle,numpy as np
from PIL import Image
from scipy import ndimage as nd
import atlasg as g
M=3; W='/tmp/claude-0/s/198941850439/scratchpad/'
C_,D_=pickle.load(open(W+'anim/lamina02.pkl','rb')); ORIG=dict(C_); _r=None
def hoja():
    global _r
    if _r is None:
        r=np.asarray(Image.open(W+'laminas-nuevas/a.jpg').convert('RGB')).astype(np.float32); c,a=g.limpia(r); p=np.concatenate([c*a[...,None],a[...,None]*255],-1); _r=[Image.fromarray(p[...,i].astype(np.float32),'F') for i in range(4)]
    return _r
def pieza(n):   # a 4 puntos, con M puntos de aire, premultiplicado
    _,w,h,z,x,y=next(d for d in D_ if d[0]==n); k=2000/2048; z*=k;x*=k;y*=k
    q=np.stack([np.asarray(i.transform(((w+2*M)*16,(h+2*M)*16),Image.EXTENT,(x-M*z,y-M*z,x+(w+M)*z,y+(h+M)*z),Image.BICUBIC).resize(((w+2*M)*4,(h+2*M)*4),Image.BOX)) for i in hoja()],-1).clip(0,255); q[q[...,3]<12]=0; return q
def rec(z):
    ys,xs=np.where(z[...,3]>11); b=xs.min(),ys.min(),xs.max()+1,ys.max()+1; A=z[...,3:]; c=np.where(A>0,z[...,:3]/np.maximum(A,1)*255,0)
    return int(b[0])-M*4,int(b[1])-M*4,np.dstack([c,A]).round().clip(0,255).astype('u1')[b[1]:b[3],b[0]:b[2]]
def sobre(z,p,x,y):
    h,w=p.shape[:2]; x,y=int(round(x)),int(round(y)); y0,x0=max(0,-y),max(0,-x);p=p[y0:,x0:];y=max(y,0);x=max(x,0);h=min(p.shape[0],z.shape[0]-y);w=min(p.shape[1],z.shape[1]-x);v=z[y:y+h,x:x+w];p=p[:h,:w];v[:]=p+v*(1-p[...,3:]/255)
def lienzo(f,h,w):
    z=np.zeros(((h+2*M)*4,(w+2*M)*4,4),np.float32);_,l,t,o=f[:4];z[t+12:t+12+o.shape[0],l+12:l+12+o.shape[1]]=o;z[...,:3]*=z[...,3:]/255;return z
def aplica(L):
    B={f[0]:f for f in pickle.load(open(W+'ojos/base.pkl','rb'))}; V={f[0]:f for f in pickle.load(open(W+'ojos/hechas-antes.pkl','rb'))}; R={}
    o0=B['283_0_0'][4]; n0=pieza('mercader')
    for i in [k for k in B if k.startswith('283_0_')]:
        o=B[i][4]; d=np.zeros((o.shape[0]+2*M,o.shape[1]+2*M)); d[M:-M,M:-M]=o!=o0
        d=nd.binary_dilation(d,iterations=1).astype(np.float32); m=np.asarray(Image.fromarray(d).resize((d.shape[1]*4,d.shape[0]*4),0)); m=nd.gaussian_filter(m,1.6)[...,None]
        v=lienzo(V[i],*o.shape); v[...,:3]=np.minimum(v[...,:3]*1.15+6*(v[...,3:]>0),v[...,3:]); q=n0*(1-m)+v*m
        if i=='283_0_5':   # las dos manos iguales
            e=(9.9+M)*4; x=np.arange(n0.shape[1]); k=np.clip(np.round(2*e-x),0,n0.shape[1]-1).astype(int); u=np.clip((x-e)/6+.5,0,1)[None,:,None]; y=np.arange(n0.shape[0]); f=np.clip(np.minimum(y-(11+M)*4,(26+M)*4-y)/8,0,1)[:,None,None]; u=u*f; q=n0*(1-u)+n0[:,k]*u
        R[i]=rec(q)
    bal=pieza('balanza'); pes=pieza('pesas'); l,n=nd.label(pes[...,3]>60); P=[]
    for j in range(1,n+1):
        ys,xs=np.where(l==j)
        if len(ys)>40: q=pes*nd.binary_dilation(l==j,iterations=2)[...,None]; P.append(q[max(ys.min()-2,0):ys.max()+3,max(xs.min()-2,0):xs.max()+3])
    print('pesas',[p.shape for p in P]); p0=min(P,key=lambda p:p.shape[0])
    im=[Image.fromarray(p0[...,i],'F').resize((21,27),3) for i in range(4)]; p0=np.stack([np.asarray(i) for i in im],-1).clip(0,255)
    # el brazo que lleva y trae las pesas, entero: manga, mano y pesa. De cada postura, dónde está la mano
    def brazo(hx,hy,pesa):
        K=4; z=n0.copy(); H_,W_=z.shape[0]*K,z.shape[1]*K; Y,X=np.mgrid[:H_,:W_].astype(np.float32); X=(X+.5)/4/K-M; Y=(Y+.5)/4/K-M
        from PIL import ImageDraw
        def forma(pts,bl=.35):
            m=Image.new('L',(W_,H_)); ImageDraw.Draw(m).polygon([((x+M)*4*K,(y+M)*4*K) for x,y in pts],fill=255); m=nd.gaussian_filter(np.asarray(m).astype(np.float32)/255,bl*4*K); return m
        def pinta(z,col,al):
            al=np.clip(al,0,1); q=np.dstack([col*al[...,None],al*255]); q=np.stack([q[...,c].reshape(z.shape[0],K,z.shape[1],K).mean((1,3)) for c in range(4)],-1); z[:]=q+z*(1-q[...,3:]/255)
        # lo que tapaba la otra mano: el pecho de la túnica, en sombra
        pinta(z,np.ones((H_,W_,3))*np.array((27,25,29.)),np.clip(1.25-np.hypot((X-11.9)/2.7,(Y-16.6)/3.3),0,1)*3)
        cod=(17.3,20.4); ma=[(13.2,13.2),(hx-2.1,hy+1.9),(hx-.2,hy+1.2),(hx+1.9,hy+1.7),(max(hx+1.7,18.1),(hy+19)/2),(18.6,18.2),cod,(15.1,20.2),(13.4,17.4)]
        f=forma(ma); d=(f-.5)
        fo=np.clip(.55+.45*np.sin((X*1.15+Y*.30)*3.4+.7)*np.clip((Y-hy-1.5)/3,0,1),0,1); ba=np.clip((20.5-Y)/9,0,1); lu=np.clip(.22+.62*(fo**1.6)*ba+.35*np.clip((f-.5)*2,0,1)-.25*np.clip((X-16.5)/2.5,0,1),0,1)[...,None]
        col=np.array((38,40,44.))*(1-lu)+np.array((122,124,126.))*lu
        pinta(z,np.ones((H_,W_,3))*np.array((26,16,30.)),(forma(ma,.35)-.18)*14); pinta(z,col,(f-.56)*14)
        bo=np.hypot((X-hx)/2.0,(Y-hy-1.9)/.85); pinta(z,np.ones((H_,W_,3))*np.array((22,20,24.)),(1-bo)*4)   # la boca de la manga
        x0,y0,x1,y1=[int((v+M)*4) for v in (6.0,14.9,10.0,19.3)]; p=n0[y0:y1,x0:x1].copy(); u=p[...,:3]/np.maximum(p[...,3:],1)*255; w=np.clip((u[...,0]-u[...,2]-50)/45,0,1)*(u[...,0]>95); w=nd.gaussian_filter(nd.binary_closing(w>.4,iterations=3).astype(np.float32),.6)[...,None]; p=p*w; p=p[:,::-1]
        ys,xs=np.where(w[:,::-1,0]>.3); p=p[ys.min():ys.max()+1,xs.min():xs.max()+1]
        if pesa: sobre(z,p0,(hx-2.3+M)*4-p0.shape[1]/2,(hy+1.4+M)*4-p0.shape[0])
        sobre(z,p,(hx+M)*4-p.shape[1]/2,(hy+M)*4-p.shape[0]/2); return z
    for i,(hx,hy,pe) in {'283_0_1':(14.3,11.2,1),'283_0_2':(17.6,9.3,1),'283_0_3':(13.2,11.4,0),'283_0_4':(12.4,14.3,0),'283_0_8':(17.2,9.3,0)}.items():
        R[i]=rec(brazo(hx,hy,pe))
    def panes(o):   # a qué altura cuelga cada plato
        w=((o&255)>200)&((o>>8&255)>200)&((o>>16&255)>200); return [np.where(w[:,a:b].any(1))[0].max()+1 if w[:,a:b].any() else None for a,b in((3+e0,11+e0),(26+e0,34+e0))]
    e0=0; base=None
    for i in [k for k in B if k.startswith('283_1_')]:
        o=B[i][4]; h,w=o.shape; e0=w-34; a=panes(o); base=base or a; dy=[a[0]-base[0],a[1]-base[1]]; z=np.zeros(((h+2*M)*4,(w+2*M)*4,4),np.float32); ox=(w-31)*4
        cx=(18-3+M)*4; q=np.zeros_like(bal)   # la cruz gira con los platos; el pie no
        for x in range(bal.shape[1]):
            t=(x-cx)/4; s=(dy[0] if t<0 else dy[1])*min(1,max(0,abs(t)-1.5)/4.5)*4; col=bal[:,x]; yy=np.arange(bal.shape[0])-s
            for ch in range(4): q[:,x,ch]=np.interp(yy,np.arange(bal.shape[0]),col[:,ch])
        pie=(20+M)*4; br=bal.copy(); br[pie:]=0; zz=np.zeros_like(q)
        for x in range(bal.shape[1]):
            t=(x-cx)/4; s=(dy[0] if t<0 else dy[1])*min(1,max(0,abs(t)-1.5)/4.5)*4; yy=np.arange(bal.shape[0])-s
            for ch in range(4): zz[:,x,ch]=np.interp(yy,np.arange(bal.shape[0]),br[:,x,ch])
        q=bal.copy(); q[:pie]=0; sobre(zz,q,0,0); q=zz; an=slice(int(cx-3*4),int(cx+3*4)); q[(17+M)*4:pie,an]=bal[(17+M)*4:pie,an]
        oscuro=((o&255)<75)&((o>>8&255)<85)&((o>>16&255)<85)&(o!=0)
        sobre(z,q,ox,0)
        if oscuro[max(a[0]-8,0):a[0]-2,3+e0:11+e0].sum()>11: sobre(z,p0,(7.3+e0+M)*4-p0.shape[1]/2,(a[0]-1.2+M)*4-p0.shape[0])
        u,k=nd.label(o!=0,np.ones((3,3))); sitios=[]
        for (ys,xs) in nd.find_objects(u):
            if ys.start>=17 and xs.stop-xs.start<14 and xs.start<14: sitios.append((xs.start,xs.stop,ys.start,ys.stop))
        print(i,o.shape,a,sitios)
        R[i]=(z,sitios,P,o)
        pts=[]
        for x0,x1,y0,y1 in sitios:
            if x1-x0<=6: pts.append(((x0+x1)/2,y1))
            else: pts+= [(x0+2.5,y0+6),(x1-2.5,y0+7),(x0+5.7,y1)] if (x1-x0>11) else [(x1-2.5,y0+6),(x0+2.5,y1)]
        for x,y in sorted(pts,key=lambda p:p[1]): sobre(z,p0,(x+M)*4-p0.shape[1]/2,(y+M)*4-p0.shape[0]+1)
        R[i]=rec(z)
    return [(f[0],)+R[f[0]] if f[0] in R else f for f in L]
if __name__=='__main__':
    L=[f[:4] for f in pickle.load(open(W+'ojos/hechas.pkl','rb'))]; N={f[0]:f for f in aplica(L)}; B={f[0]:f for f in pickle.load(open(W+'ojos/base.pkl','rb'))}
    S=Image.new('RGB',(1960,800),(96,140,72));x=0;y=0
    S=Image.new('RGB',(1960,900),(96,140,72))
    for i in sorted(k for k in N if k.startswith('283')):
        if i=='283_1_0': x=0;y=400
        o=B[i][4];im=Image.fromarray(np.stack([o&255,o>>8&255,o>>16&255,np.where(o,255,0)],-1).astype('u1')).resize((o.shape[1]*6,o.shape[0]*6),0);S.paste(im,(x+20,y),im);_,l,t,q=N[i];im=Image.fromarray(q);im=im.resize((im.width*3//2,im.height*3//2));S.paste(im,(x+20+l*3//2,y+200+t*3//2),im);x+=280
    S.save('q.png')
