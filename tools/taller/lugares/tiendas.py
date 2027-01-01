# tiendas.py <horno> <salida>: los emblemas de las dos tiendas de Krysta: la vasija del mercader y la gema de la Magitienda
import sys,pickle,numpy as np
from PIL import Image,ImageDraw,ImageFilter
from mira import claves
K,F=pickle.load(open(sys.argv[1]+'.pkl','rb'));I={k:i for i,k in enumerate(K)};A=np.load(sys.argv[1]+'.npy')
k=claves(np.fromfile('visn/00A.0','<u4').reshape(1280,1024));S=8
def pon(im,f,x,y,w,h):  # f pinta en un lienzo S veces mayor de w×h
    g=Image.new('RGBA',(w*S,h*S));f(ImageDraw.Draw(g),g);g=g.resize((w,h),Image.LANCZOS);im.alpha_composite(g,(x,y))
def curva(P,n=24):  # por los puntos, suave y cerrada
    P=np.array(P,float);r=[]
    for i in range(len(P)):
        a,b,c,d=P[i-1],P[i],P[(i+1)%len(P)],P[(i+2)%len(P)]
        for t in np.linspace(0,1,n,endpoint=False): r.append(tuple(.5*((2*b)+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3)))
    return r
LIN=(40,20,14,255)
def vasija(u):  # en un cuadro de 40 de ancho y 46 de alto, a escala u
    def f(d,g):
        s=S*u;e=lambda P:[(x*s,y*s) for x,y in P]
        izq=[(7,3),(11,9),(12,14),(5,21),(2,29),(5,37),(13,43)];cont=e(curva([(x,y) for x,y in izq]+[(40-x,y) for x,y in izq[::-1]]))
        m=Image.new('L',g.size);ImageDraw.Draw(m).polygon(cont,fill=255)
        b=Image.new('RGBA',g.size,(112,54,30,255));q=ImageDraw.Draw(b)
        q.ellipse((6*s,19*s,31*s,42*s),fill=(150,80,40,255));q.ellipse((9*s,21*s,26*s,37*s),fill=(190,116,58,255));q.ellipse((12*s,23*s,20*s,31*s),fill=(228,166,92,255))
        b=b.filter(ImageFilter.GaussianBlur(1.6*s));q=ImageDraw.Draw(b)
        for y,c in((17,(226,172,72,255)),(33.5,(226,172,72,255))): q.arc((-4*s,(y-9)*s,44*s,(y+3)*s),20,160,fill=LIN,width=int(3.4*s));q.arc((-4*s,(y-9)*s,44*s,(y+3)*s),20,160,fill=c,width=int(2*s))
        g.paste(b,(0,0),m);d.line(cont+cont[:1],fill=LIN,width=int(2*s),joint='curve')
        d.ellipse((6*s,.8*s,34*s,8.5*s),fill=(176,106,54,255),outline=LIN,width=int(1.6*s));d.ellipse((10.5*s,2.6*s,29.5*s,7*s),fill=(44,20,16,255))
        for a in(0,1):
            o=[(8,8),(1,12),(4,20)];o=[(40-x,y) if a else (x,y) for x,y in o];d.line(e(o),fill=LIN,width=int(3.6*s),joint='curve');d.line(e(o),fill=(176,106,54,255),width=int(1.7*s),joint='curve')
    return f
def gema(u):
    def f(d,g):
        s=S*u;e=lambda P:[(x*s,y*s) for x,y in P]
        A_=[(11,2),(29,2),(38,13),(20,43),(2,13)];c=[(13,13),(27,13)]
        d.polygon(e(A_),fill=(206,120,28,255))
        for P,k_ in(([(11,2),(2,13),(13,13)],(236,160,48)),([(11,2),(29,2),(27,13),(13,13)],(255,226,130)),([(29,2),(38,13),(27,13)],(214,128,34)),([(2,13),(13,13),(20,43)],(222,140,38)),([(13,13),(27,13),(20,43)],(248,190,72)),([(27,13),(38,13),(20,43)],(160,78,24))): d.polygon(e(P),fill=k_+(255,))
        d.polygon(e([(14,15),(19,15),(19,33)]),fill=(255,232,160,255));d.polygon(e([(14,4),(20,4),(17,10),(15,11)]),fill=(255,250,220,255))
        for a,b in(((2,13),(38,13)),((11,2),(13,13)),((29,2),(27,13)),((13,13),(20,43)),((27,13),(20,43))): d.line(e([a,b]),fill=(110,52,18,255),width=int(.9*s))
        d.line(e(A_+A_[:2]),fill=LIN,width=int(2.1*s),joint='curve')
    return f
def cuelga(im,f,x,w,h,y):
    pon(im,f,x,y,w,h)
n=lambda y,x:I[int(k[y,x])]
# los que cuelgan: el palo y su puntal se quedan; lo demás, hierba
hier=A[n(44,45)];
for x,(f,w,h) in((45,(vasija(1.03),42,47)),(53,(gema(1.0),41,46))):
    b=A[n(45,x)].copy();yy,xx=np.mgrid[:64,:64];fuera=(yy>=12)&(xx<=49)&~((xx>44)&(yy<22)&(xx>44+(yy-12)*.6))
    b[fuera]=A[n(46,x)][(yy[fuera]*31)//64,xx[fuera]]
    im=Image.fromarray(b);d=ImageDraw.Draw(im)
    for cx in(14,31): d.line((cx,11,cx,20),fill=LIN[:3]+(255,),width=3);d.line((cx,11,cx,19),fill=(196,150,70,255),width=1)
    pon(im,f,2,15,w,h);im.putalpha(255);A[n(45,x)]=np.asarray(im)
# los tablones: la madera y las patas del de la flecha
t=np.concatenate([A[n(46,17)],A[n(47,17)]]).copy();w_=t.copy()
for y in range(52,88): # la flecha, fuera: la veta de al lado
    z=t[y,51:55].astype(float).mean(0);z0=t[y,8:13].astype(float).mean(0)
    for x in range(12,52): q=(x-12)/39;w_[y,x]=(z0*(1-q)+z*q+ (t[44+(y%6),x].astype(float)-t[44+(y%6),12:52].mean(0))*.6).clip(0,255)
w_[...,3]=255
def letras(d,x,y,P,u=1.):
    for p in P: q=[((x+a*u)*S,(y+b*u)*S) for a,b in p];d.line(q,fill=(74,36,18,255),width=int(1.9*S),joint='curve')
for x,f in((45,'v'),(53,'g')):
    im=Image.fromarray(w_)
    if f=='v':
        pon(im,lambda d,g:letras(d,13,51,[[(0,0),(9,0)],[(14,0),(22,0)],[(27,0),(36,0)],[(0,5),(5,5)],[(10,5),(22,5)],[(27,5),(32,5)]],1.),0,0,64,128);pon(im,vasija(.56),21,62,23,26)
    else:
        pon(im,gema(.72),7,53,29,32);pon(im,lambda d,g:letras(d,39,57,[[(0,0),(5,0)],[(9,0),(14,0)],[(0,6),(9,6)],[(0,12),(4,12)],[(8,12),(14,12)],[(0,18),(10,18)]],1.),0,0,64,128)
    a=np.asarray(im);A[n(46,x)]=a[:64];A[n(47,x)]=a[64:]
pickle.dump((K,F),open(sys.argv[2]+'.pkl','wb'));np.save(sys.argv[2]+'.npy',A)
