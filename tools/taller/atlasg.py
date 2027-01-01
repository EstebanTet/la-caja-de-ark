import json,struct,sys,os,numpy as np
from PIL import Image
from scipy import ndimage as nd
from concurrent.futures import ProcessPoolExecutor
D='/home/user/la-caja-de-ark/app/src/main/assets/gente/'
M=3
def limpia(r):
    m=np.minimum(r[...,0],r[...,2])-r[...,1]
    bg=m>185;banda=nd.binary_dilation(bg,iterations=3)&~bg
    seguro=~bg&~banda;seguro|=(~bg&(m<40)&~nd.binary_dilation(bg,iterations=1))
    d,(iy,ix)=nd.distance_transform_edt(~seguro,return_indices=True)
    F=r[iy,ix];mF=np.minimum(F[...,0],F[...,2])-F[...,1]
    a=np.where(seguro,1,np.clip(1-(m-mF)/np.maximum(255-mF,60),0,1));a=np.where(bg|(d>6),0,a)
    a=np.clip((a-.25)/.6,0,1)
    # lo pequeño que queda lejos de todo no existe
    un=np.clip((r-(1-a[...,None])*np.array([255,0,255]))/np.maximum(a[...,None],.3),0,255)
    c=np.where((a[...,None]>.75)&~banda[...,None],r,F*.6+un*.4)
    c=np.where(seguro[...,None],r,c);return c,a
def lamina(s):
    g,n=s['grupo'],s['lamina'];M=1 if g=='flojos' else 3;fl=s['grupo']=='flojos';k5=s['k'] if fl else 5.5;r=np.asarray(Image.open('../vuelta/final-%d.png'%(n+3) if fl else next(f for f in('%s-hechas/fino-%02d.png'%(g,n),'%s-hechas/suave-%02d.png'%(g,n)) if os.path.exists(f))).convert('RGB')).astype(np.float32)
    c,a=limpia(r);p=np.concatenate([c*a[...,None],a[...,None]*255],-1);ch=[Image.fromarray(p[...,i].astype(np.float32),'F') for i in range(4)];out=[]
    for id,x,y in s['dibujos']:
        w,h=T[id];q=np.stack([np.asarray(i.transform(((w+2*M)*8,(h+2*M)*8),Image.EXTENT,((x-M)*k5,(y-M)*k5,(x+w+M)*k5,(y+h+M)*k5),Image.BICUBIC).resize(((w+2*M)*4,(h+2*M)*4),Image.BOX)) for i in ch],-1)
        A=q[...,3].clip(0,255);l,k=nd.label(A>40)
        A[A<12]=0;ys,xs=np.where(A>0)
        if not len(ys): print('vacío',id);continue
        b=xs.min(),ys.min(),xs.max()+1,ys.max()+1;C=(q[...,:3]/np.maximum(q[...,3:],1)*255).clip(0,255);C[A==0]=0
        o=np.dstack([C,A]).round().astype('u1')[b[1]:b[3],b[0]:b[2]];out.append((id,int(b[0])-M*4,int(b[1])-M*4,o))
    return out
def rd(l):
    b=open('dump-%s.bin'%l,'rb').read();p=0
    while p<len(b):
        h=np.frombuffer(b[p:p+48],'<i4').tolist();p+=48;w,hh=h[10:];yield h,np.frombuffer(b[p:p+w*hh*4],'<u4').reshape(hh,w);p+=w*hh*4
def pat(a):
    _,i,v=np.unique(a.ravel(),return_index=True,return_inverse=True);r=np.argsort(np.argsort(i));return bytes(str(a.shape),'ascii')+r[v].astype('u1').tobytes()
S=[s for s in json.load(open('paquete4/sitios.json')) if s['grupo'] in('gente','animales')]
FL=[dict(s,k=11*2048/2046) for s in json.load(open('../iconos2/personajes.json'))] if os.path.exists('../vuelta/final-4.png') else []
_n={d[0] for s in FL for d in s['dibujos']};S=[dict(s,dibujos=[d for d in s['dibujos'] if d[0] not in _n]) for s in S]+FL
T={};pasos=[]
ids={i for s in S for i,_,_ in s['dibujos']};de={}
for h,a in rd('es'):
    ys,xs=np.where(a!=0)
    if not len(ys): continue
    c=a[ys.min():ys.max()+1,xs.min():xs.max()+1];A,B=pat(c),pat(c[:,::-1]);k=min(A,B);id='%d_%d_%d'%tuple(h[:3])
    if k not in de: de[k]=(id,A==k,A==B);T[id]=c.shape[::-1]
    r=de[k]
    if r[0] in ids: pasos.append((h[0],h[3],r[0],0 if A==B else int((A==k)!=r[1]),int(xs.min())+h[4]-h[6],int(ys.min())+h[5]-h[7],h[8]))
if __name__=='__main__':
    import pickle; F=pickle.load(open('../ojos/hechas.pkl','rb'))  # ojos/base.py y ojos/monta.py
    import tienda; F=[f[:4] for f in tienda.aplica(F)]
    F2,T2,p2,HU=pickle.load(open('../objetos/sueltos.pkl','rb')); F+=F2; T.update(T2); pasos=[p for p in pasos if p[2] not in T2]+p2; pasos.sort(key=lambda p:p[0])  # mundo/sueltos.py
    import cosas; F3,T3,p3=cosas.hazlas({p[2] for p in pasos}); F+=F3; T.update(T3); pasos+=p3; pasos.sort(key=lambda p:p[0])
    import monstruos; F4,T4,p4,_=monstruos.hazlas(); ya={(p[0],p[1]) for p in pasos}; F+=F4; T.update(T4); pasos+=[p for p in p4 if (p[0],p[1]) not in ya]; pasos.sort(key=lambda p:p[0])
    print(len(F),len(ids),len(pasos));F.sort(key=lambda f:-f[3].shape[0])
    H=[];pos={};N=2048   # línea del horizonte: cada uno, donde quede más abajo
    F.sort(key=lambda f:(-f[3].shape[0],-f[3].shape[1]))
    # la gente en las cinco primeras; los monstruos, aparte y cada uno en su hoja: solo se abren cuando salen
    suyos=set(T4);por={}
    for f in F:
        if f[0] in suyos: por.setdefault(f[0].split('_')[0],[]).append(f)
    def pon(F,H,desde):
        for id,l,t,o in F:
            h,w=o.shape[:2]
            for n in range(desde,len(H)+1):
                if n==len(H): H.append((np.zeros((N,N,4),'u1'),np.zeros(N+w+1,int)[:N]))
                top=np.lib.stride_tricks.sliding_window_view(H[n][1],w).max(1);x=int(np.argmin(top));y=int(top[x])
                if y+h<=N: break
            im,sky=H[n];im[y:y+h,x:x+w]=o;sky[x:x+w+1]=y+h+1;pos[id]=(n,x,y,w,h,l,t)
    pon([f for f in F if f[0] not in suyos],H,0);assert len(H)==5
    A=lambda c:sum(f[3].shape[0]*f[3].shape[1] for s in c for f in por[s]);C=[]
    for s in sorted(por,key=lambda s:-A([s])):
        c=next((c for c in C if A(c+[s])<.86*N*N),None)
        if c is None: C.append([s])
        else: c.append(s)
    for c in C: d=len(H);pon(sorted((f for s in c for f in por[s]),key=lambda f:(-f[3].shape[0],-f[3].shape[1])),H,5);print(d,c,len(H)-d)
    H=[(im,[(0,0,int(sky.max()))]) for im,sky in H]
    import os;os.makedirs(D,exist_ok=True)
    for n,(im,_) in enumerate(H): Image.fromarray(im).save(D+('gente-%d.webp'%n if n<5 else 'monstruos-%d.webp'%(n-5)),quality=88,method=5,alpha_quality=90,exact=False)
    num={id:i for i,id in enumerate(pos)}
    b=b'GEN1'+struct.pack('<HH',len(pos),len(pasos))
    for id,(n,x,y,w,h,l,t) in pos.items(): b+=struct.pack('<HHHHHhhHH',n,x,y,w,h,l,t,T[id][0],521 if id[0]=='c' else 522 if cosas.vista(id) else int(id.split('_')[0]))
    for s,at,id,mi,x,y,wide in pasos: b+=struct.pack('<HHHHhhH',s,at,num[id],mi,x,y,wide)
    b+=b'SUE1'+struct.pack('<IIH',0x34911A,0x3490BB,len(HU))   # los de la hoja común: su paleta en cada cartucho, y las piezas de cada uno
    for id,mi,x,y,wide,pal,ps in HU:
        b+=struct.pack('<HHhhHBB',num[id],mi,x,y,wide,pal,len(ps))
        for x0,x1,yy,big,turn,pp,hu in ps: b+=struct.pack('<hhhBBBxQ',x0,x1,yy,big,turn,pp,hu)
    open(D+'gente.bin','wb').write(b);print(len(H),'hojas',[sum(e[2] for e in s) for _,s in H],len(b))
