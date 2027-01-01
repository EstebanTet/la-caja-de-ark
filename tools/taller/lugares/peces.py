# peces.py <horno> <salida> <pix.bin>: los dos peces de las peceras, limpios, en cada uno de los once dibujos del juego
import sys,pickle,numpy as np
from PIL import Image,ImageDraw,ImageFilter
from mira import claves
K=10;P=np.fromfile(sys.argv[3],'<u4').reshape(11,2,32,16)&0xffffff; BR={0x4a6bad:0,0x42428c:1}
def peces(i):
    a=P[i,0]; q=[(x,y,BR[int(a[y,x])]) for y in range(10,21) for x in range(3,15) if int(a[y,x]) in BR]; q=np.array(q,float); q.T[0]
    m=np.array([q[:,0].min(),q[:,0].max()])
    for _ in range(9): g=np.abs(q[:,:1]-m).argmin(1); m=np.array([q[g==j,0].mean() for j in(0,1)])
    out=[]
    for j in(0,1):
        s=q[g==j]; p=s[:,:2]; o=p.mean(0); u=np.linalg.svd(p-o,full_matrices=False)[2][0] if len(s)>1 else np.array([1,0]); d=s[s[:,2]==1][:,:2]; l=s[s[:,2]==0][:,:2]
        if len(d) and len(l) and (l.mean(0)-d.mean(0))@u<0: u=-u
        out.append(((o+.5)*4,u,len(s)))
    return out
CX,CY,R=31.6,66.4,24.3
def pez(im,o,u,t):
    # de lado: cuerpo, cola y aleta, a K puntos
    d=ImageDraw.Draw(im); v=np.array([-u[1],u[0]]); v=v if v[1]>0 else -v; L=6.6; H=3.1
    q=lambda a,b:tuple(float(z)*K for z in (o+u*a+v*b))
    cola=[q(-L*.75,0),q(-L*1.45,-H*1.15),q(-L*1.2,0),q(-L*1.5,H*1.1)]; cu=[q(L*np.cos(a)*(1 if np.cos(a)>0 else 1.05),H*np.sin(a)*(1-.25*max(-np.cos(a),0))) for a in np.linspace(0,2*np.pi,60)]; al=[q(1.6,-H*.8),q(-1.2,-H*1.65),q(-3.2,-H*.65)]
    for w,col in((1.5,(120,44,22)),(0,None)):
        for z,c0 in((cola,(240,140,52)),(al,(226,112,40)),(cu,(246,128,38))):
            if col: d.polygon(z,fill=col); d.line(z+[z[0]],fill=col,width=int(w*K),joint='curve')
            else: d.polygon(z,fill=c0)
    d.polygon([q(L*.8*np.cos(a),-H*.35+H*.42*np.sin(a)) for a in np.linspace(0,2*np.pi,40)],fill=(255,178,84)); d.polygon([q(L*.7*np.cos(a)-.3,H*.55+H*.28*np.sin(a)) for a in np.linspace(0,2*np.pi,40)],fill=(222,92,30))
    e=q(L*.58,-H*.12); r=.85*K; d.ellipse((e[0]-r,e[1]-r,e[0]+r,e[1]+r),fill=(34,24,40)); r=.3*K; d.ellipse((e[0]-r*1.6,e[1]-r*1.8,e[0]+r*.4,e[1]+r*.2),fill=(255,255,255))
y,x=np.mgrid[:128*K,:64*K].astype(np.float32); x=(x+.5)/K; y=(y+.5)/K; r=np.hypot(x-CX,y-CY)/R
def agua():
    t=np.clip((y-CY+R)/(2*R),0,1)[...,None]; a=np.array([226,240,250])*(1-t)+np.array([124,158,212])*t; a=a*(1-.28*np.clip(r-.55,0,1)[...,None])
    sup=CY-R*.52; s=((x-CX)/(R*.83))**2+((y-sup)/3.1)**2; a=np.where((y<sup)[...,None]&(s>1)[...,None],np.array([236,241,250]),a); a=np.where((s<1)[...,None],np.array([206,229,246]),a); a=np.where((np.abs(s-1)<.13)[...,None],np.array([250,253,255]),a); return a
AG=agua()
def brillo(a):
    def mez(m,c,k): 
        nonlocal a; m=np.asarray(Image.fromarray((m*255).astype('u1')).filter(ImageFilter.GaussianBlur(K*.45))).astype(np.float32)[...,None]/255*k; a=a*(1-m)+np.array(c)*m
    X,Y=x-CX,y-CY; mez(((X+11.5)*.8+(Y+11)*.6)**2/40+((Y+11)*.8-(X+11.5)*.6)**2/9<1,(255,255,255),.92); mez((np.abs(r-.83)<.05)&(X>6)&(Y>3)&(Y<17),(226,240,255),.75); mez((np.abs(r-.84)<.035)&(X<-9)&(Y>4)&(Y<14),(214,230,250),.5); return a
def pinta(i,base):
    im=Image.fromarray(AG.round().astype('u1')); 
    for o,u,n in peces(i):
        o=o.copy(); w=o-(CX,CY); m=np.hypot(*w); o=(CX,CY)+w*min(1,R*.60/max(m,1)); o[1]=max(o[1],CY-R*.14); pez(im,o,u,i)
    a=brillo(np.asarray(im).astype(np.float32)); m=np.clip((1-r)*R/.9+.5,0,1)[...,None]*np.ones(4); z=np.dstack([a*m[...,:1],m[...,:1]*255]); z=np.stack([np.asarray(Image.fromarray(z[...,k].astype(np.float32),'F').resize((64,128),Image.BOX)) for k in range(4)],-1); al=z[...,3:]/255
    return (z[...,:3]+base*(1-al)).clip(0,255).round().astype('u1')
if __name__=='__main__':
    Q,F=pickle.load(open(sys.argv[1]+'.pkl','rb'));T=np.load(sys.argv[1]+'.npy');I={k:i for i,k in enumerate(Q)};n=0;S=[];DE={}   # dos dibujos que comparten media pecera llevan los peces en el mismo sitio
    for i in range(11):
        for j in range(2):
            c=claves(P[i,j].reshape(32,16))[:,0];t=[I.get(int(v),-1) for v in c];print(i,j,t,end=' ')
            if min(t)<0: continue
            for v in t: DE.setdefault(v,i)
            p=pinta(min(DE[v] for v in t),np.vstack([T[t[0],...,:3],T[t[1],...,:3]]).astype(np.float32));S.append(np.hstack([np.vstack([T[t[0],...,:3],T[t[1],...,:3]]),p]));n+=1
            for h in (0,1): T[t[h],...,:3]=p[h*64:h*64+64]
    print('\npeceras',n)
    if S: Image.fromarray(np.hstack(S[:10])).save('q6.png')
    np.save(sys.argv[2]+'.npy',T);pickle.dump((Q,F),open(sys.argv[2]+'.pkl','wb'))
