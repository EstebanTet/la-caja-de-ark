# torre.py <horno> <salida>: la fachada de las torres (la cadena, eslabón a eslabón, y las caras de plata) y la mesa del Adivino
import sys,pickle,numpy as np
from PIL import Image,ImageDraw
from scipy.ndimage import gaussian_filter as G
from mira import claves,C
from kuwa import suave,nitido
K,F=pickle.load(open(sys.argv[1]+'.pkl','rb'));A=np.load(sys.argv[1]+'.npy');I={k:i for i,k in enumerate(K)};HECHO={}
def lugar(m,l=0):
    w,h=C[m][:2];a=np.fromfile('visn/%03X.%d'%(m,l),'<u4').reshape(h*16,w*16);return np.stack([a>>s&255 for s in(0,8,16)],-1).astype(float),claves(a)
def coge(k,x,y,w,h):
    o=np.zeros((h*64,w*64,3),'f4')
    for j in range(h):
        for i in range(w):
            n=I.get(int(k[y+j,x+i]))
            if n is not None:o[j*64:j*64+64,i*64:i*64+64]=A[n,...,:3]
    return o
def deja(k,x,y,o):
    for j in range(o.shape[0]//64):
        for i in range(o.shape[1]//64):
            n=I.get(int(k[y+j,x+i]))
            if n is None or n in HECHO: continue
            HECHO[n]=1;A[n,...,:3]=o[j*64:j*64+64,i*64:i*64+64].clip(0,255).round();A[n,...,3]=255
S=4   # puntos de dibujo por punto pintado
def eslabon(lienzo,cx,cy,rx,ry,gr,luz=1.,parte=None,cuadro=2.6):
    # un aro de alambre redondo: sombra, metal con su volumen y su brillo; [parte] 'alto' o 'bajo' para enlazarlos
    H,W_=lienzo.shape[:2];y,x=np.mgrid[:H,:W_].astype('f4');u=(x+.5)/S/4-cx;v=(y+.5)/S/4-cy
    q=(np.abs(u/rx)**cuadro+np.abs(v/ry)**cuadro)**(1/cuadro);gu=np.gradient(q,axis=1);gv=np.gradient(q,axis=0);g=np.hypot(gu,gv)*S*4+1e-6
    d=(q-1)/g/gr                       # de -1 a 1 a lo ancho del alambre
    al=np.clip((1-np.abs(d))*gr*S*4/2+.5,0,1)
    nx,ny=gu/(np.hypot(gu,gv)+1e-6)*d,gv/(np.hypot(gu,gv)+1e-6)*d;nz=np.sqrt(np.clip(1-nx**2-ny**2,0,1))
    dif=np.clip(.55*nx-.5*ny+.67*nz,0,1)*luz;t=dif[...,None]
    col=np.array((34,36,58.))*(1-t)+np.array((150,176,214.))*t;b=np.clip((dif/max(luz,.1)-.80)/.2,0,1)[...,None]**1.5*luz;col=col+(np.array((240,246,255.))-col)*b*.95
    col=col*(1-np.clip((np.abs(d)-.72)/.28,0,1)*.75)[...,None]
    if parte=='alto': al=al*np.clip((-v+.2)*S,0,1)
    if parte=='bajo': al=al*np.clip((v+.2)*S,0,1)
    lienzo[...]=lienzo*(1-al[...,None])+col*al[...,None]
def sombra(l,cx0,cx1,y0,y1,f=.55):
    H,W_=l.shape[:2];y,x=np.mgrid[:H,:W_].astype('f4');u=(x+.5)/S/4;v=(y+.5)/S/4
    m=((u>cx0)&(u<cx1)&(v>y0)&(v<y1)).astype('f4');l*=(1-G(m,S*4*.9)*f)[...,None]
def grande(o): return np.asarray(Image.fromarray(o.clip(0,255).astype('u1')).resize((o.shape[1]*S,o.shape[0]*S),3)).astype('f4')
def chico(o): return np.asarray(Image.fromarray(o.clip(0,255).astype('u1')).resize((o.shape[1]//S,o.shape[0]//S),Image.BOX)).astype('f4')
def piedra(o,a,b,d0,lado,y0=0,y1=None):  # quita la cadena pintada: la piedra oscura de al lado, en espejo
    y1=y1 or o.shape[0];n=(b-a);s=np.arange(n)%(2*lado);s=np.where(s<lado,s,2*lado-1-s);f=o[y0:y1,d0:d0+lado][:,s].copy();f=G(f,(3,2,0))
    w=np.clip(np.minimum(np.arange(n)+1,n-np.arange(n))/6.,0,1)[None,:,None];o[y0:y1,a:b]=o[y0:y1,a:b]*(1-w)+f*w
def larga(m,x,y,h):   # colgada de su argolla, en la columna x
    _,k=lugar(m);o=coge(k,x,y,1,h);piedra(o,21,54,54,10,0,30);piedra(o,21,48,48,16,26);g=grande(o);sombra(g,5.6,11.4,1,h*16)
    for n in range(h*2): eslabon(g,7.7,14.5+8*(n-1),1.55,3.3,.62,.72)
    for n in range(h*2): eslabon(g,8.35,10.5+8*(n-1),2.35,3.2,.72,1.,None) if n else None
    eslabon(g,9.1,3.3,2.9,2.7,.8,1.)
    for n in range(h*2): eslabon(g,7.7,14.5+8*(n-1),1.55,3.3,.62,.72,'bajo') if n>1 else None
    deja(k,x,y,chico(g))
def corta(m,x,y):     # la que asoma bajo una ventana: dos bloques
    _,k=lugar(m);o=coge(k,x,y,1,2);a,b=13,45;t=np.linspace(0,1,b-a)[None,:,None];f=G(o,(4,0,0));f=f[:,a-3:a].mean(1,keepdims=True)*(1-t)+f[:,b:b+3].mean(1,keepdims=True)*t
    o[:96,a:b]=np.minimum(f,(70,52,40))[:96]*.8;g=grande(o);sombra(g,4.6,10.4,0,22)
    for v in (6.2,14.9): eslabon(g,7.6,v,1.6,3.,.62,.78)
    eslabon(g,7.3,10.7,2.3,2.9,.72);eslabon(g,7.3,19.2,2.3,2.8,.72);eslabon(g,6.9,2.9,2.6,2.3,.8)
    for v in (6.2,14.9): eslabon(g,7.6,v,1.6,3.,.62,.78,'bajo')
    deja(k,x,y,chico(g))
c,k=lugar(0x100)
z=(c[...,2]>c[...,0]+14)&(c.sum(-1)>230)

# --- la sala del Adivino: alfombra de 112 x 112 desde el bloque (36,22), mesa y cortina
import re
def adivino(m):
    c,k=lugar(m);X0,Y0=36*16,22*16;r=c[Y0:Y0+112,X0:X0+112];P=lambda x,y:r[y,x-4].copy()
    oliva,osc,rojo,oro=P(28,24),P(25,22),P(30,10),P(30,9)
    cols={}
    for v in r[0:7,8:104].reshape(-1,3): cols[tuple(v)]=cols.get(tuple(v),0)+1
    tira=sorted((np.array(v) for v in cols),key=lambda v:v.sum());oscuro,medio2,claro,dorado=(tira+[tira[-1]])[0],tira[1],tira[-2],tira[-1];negro=P(40,7)
    Q=16;y,x=np.mgrid[:112*Q,:112*Q].astype('f4');x=(x+.5)/Q+4;y=(y+.5)/Q      # en puntos del juego; x=4 es el borde del bloque
    o=np.ones((112*Q,112*Q,3),'f4')*oliva;rn=np.random.RandomState(5)
    hilo=G(rn.randn(112*Q,112*Q).astype('f4'),(1.5,6))*3+G(rn.randn(112*Q,112*Q).astype('f4'),(6,1.5))*3
    def pon(o,al,col): al=np.clip(al,0,1)[...,None];o[:]=o*(1-al)+np.asarray(col)*al
    def borde(d,w=1.): return np.clip(d*Q/w+.5,0,1)          # d: cuánto hacia dentro, en puntos del juego
    # el marco con las esquinas cortadas
    dx=np.minimum(x-11,109-x);dy=np.minimum(y-7,105-y);d=np.minimum(np.minimum(dx,dy),(dx+dy-5.5)*.7071)
    pon(o,borde(.62-np.abs(d-2.5)),oro);pon(o,borde(.5-np.abs(d-3.6)),rojo);pon(o,borde(.3-np.abs(d-4.6)),osc)
    pon(o,borde(.16-np.abs(d-2.25)),oro*.5+127)
    # las cuentas de dentro
    def bola(cx,cy,rr,col):
        y0,y1,x0,x1=[int(v*Q) for v in (cy-rr-1,cy+rr+1,cx-4-rr-1,cx-4+rr+1)];s=(slice(max(y0,0),y1),slice(max(x0,0),x1));q=np.hypot(x[s]-cx,y[s]-cy)
        pon(o[s],borde(rr+.35-q),osc);pon(o[s],borde(rr-q),rojo);pon(o[s],borde(rr*.72-np.hypot(x[s]-cx,y[s]-cy)),col);pon(o[s],borde(rr*.25-np.hypot(x[s]-cx+rr*.25,y[s]-cy+rr*.25),3),np.minimum(col*.5+127,255))
    for n in range(20): bola(21.5+4*n,14.6,1.45,oro);bola(21.5+4*n,97.4,1.45,oro)
    for n in range(20): bola(17.9,18.5+4*n,1.45,oro);bola(102.1,18.5+4*n,1.45,oro)
    # soles, lunas, estrellas y destellos
    def icono(cual,cx,cy):
        s=(slice(int((cy-4)*Q),int((cy+4)*Q)),slice(int((cx-8)*Q),int((cx)*Q)));u,v=x[s]-cx,y[s]-cy
        def dentro(u,v):
            q=np.hypot(u,v);a=np.arctan2(v,u)
            if cual=='luna': return np.minimum(3.05-q,np.hypot(u-1.55,v+.05)-2.45)
            if cual=='sol':
                f=np.abs(((a/(np.pi/4)+.5)%1)-.5)*np.pi/4;rayo=np.minimum(3.3-q*np.cos(f),(.62*(3.35-q)/1.7-q*np.sin(f)))
                return np.maximum(1.62-q,np.where(q>1.8,rayo,-.2))
            n,R_,r_=(5,3.3,1.42) if cual=='estrella' else (4,3.1,.95)
            f=np.abs((((a+np.pi/2)/(2*np.pi/n)+.5)%1)-.5)*2*np.pi/n;px,py=q*np.cos(f),q*np.sin(f);ax,ay=R_,0.;bx,by=r_*np.cos(np.pi/n),r_*np.sin(np.pi/n)
            l=np.hypot(bx-ax,by-ay);return ((bx-ax)*(py-ay)-(by-ay)*(px-ax))/l
        f=dentro(u,v)
        pon(o[s],borde(dentro(u-.15,v-.75)+.42)*.8,osc);pon(o[s],borde(f+.42),rojo);pon(o[s],borde(f),oro*.82);pon(o[s],borde(f-.30),oro)
        luz=np.clip(-(u+v)/5+.25,0,1)*borde(f-.30);pon(o[s],luz*.75,np.minimum(oro*.55+120,255))
        if cual=='sol': pon(o[s],borde(.14-np.abs(np.hypot(u,v)-1.45)),rojo*.6+oro*.4)
    for j in range(10):
        for i in range(10):
            if 1<=j<=5 and 2<=i<=7: continue
            arriba=j%2==0;cual=('destello','estrella')[i%2] if arriba else ('sol','luna')[i%2]
            if j==0 and 2<=i<=7: cual='estrella'
            icono(cual,24.5+8*i,19.5+8*j)
    o+=(hilo*(d>1)*1.1)[...,None]
    # la cenefa: medallones y una onda de oro
    for lado in range(4):
        if lado==0: t,e,M=x,7-y,None
        if lado==1: t,e,M=x,y-105,None
        if lado==2: t,e,M=y,11-x,None
        if lado==3: t,e,M=y,x-109,None
        m_=(e>0);m_=m_&((x>11)&(x<109) if lado<2 else (y>7)&(y<105));
        if not m_.any(): continue
        a=np.ones_like(o)*oscuro;c_=(t-(0 if lado<2 else 2))%8-0;c_=np.where(c_>4,c_-8,c_);q=np.hypot(c_,(e-4.1));pon(a,borde(2.55-q),medio2);pon(a,borde(1.75-q),claro);pon(a,borde(.55-np.hypot(c_+.5,e-4.6),4),claro*.6+np.array((255,210,120))*.4)
        q=np.hypot(np.abs(c_)-4,(e-4.3));pon(a,borde(1.25-q),medio2);pon(a,borde(.55-q),dorado)
        on=1.25+.75*np.cos(t*2*np.pi/4);pon(a,borde(.34-np.abs(e-on)),dorado);a*=(1-.45*np.clip(1-e/.7,0,1))[...,None];pon(a,borde(.35-e),negro)
        a+=hilo[...,None]*1.1;o[m_]=a[m_]
    for cx,cy in ((8,3.5),(112,3.5),(8,108.5),(112,108.5)):
        m_=(np.abs(x-cx)<=3.0)&(np.abs(y-cy)<=3.5);a=np.ones_like(o)*claro;q=np.hypot(x-cx,y-cy);an=np.arctan2(y-cy,x-cx);pon(a,borde(2.7-q),oscuro);pon(a,borde(1.5+.8*np.cos(an*4)-q),dorado);pon(a,borde(.7-q),medio2);o[m_]=a[m_]
    # la mesa, con los colores de esta sala
    src=open('arregla.py').read();a0=src.index('def adivina(');a1=src.index('adivina(0x1A',a0);f=src[a0:a1]
    s0=src.index('def sale(');s1=src.index('\ndef ',s0+5)
    if m==0x1F:
        for p,q in (('(196,122,84.)','(186,82,14.)'),('(112,46,40.)','(128,44,4.)'),('(64,22,26.)','(66,16,2.)'),('(206,128,86.)','(222,112,20.)'),('(246,204,146.)','(244,186,84.)')): assert p in f;f=f.replace(p,q)
    f=re.sub(r"b=np\.asarray\(q\.im\)\.copy\(\);b\[8\*S:\]=\([0-9,]+\);q\.im=Image\.fromarray\(b\);","",f)
    zona=(slice(16*Q,64*Q),slice(32*Q,80*Q))
    class Li:
        def __init__(s,*_): s.im=Image.fromarray(o[zona].clip(0,255).astype('u1'))
        def capa(s): return Image.new('RGBA',s.im.size,(0,0,0,0))
        def pon(s,cc,som=0):
            al=np.asarray(cc)[...,3].astype(float);b=G(np.roll(al,(int(1.2*Q),-int(.4*Q)),(0,1)),Q*.7)*.6;s.im.paste((14,10,18),(0,0),Image.fromarray(b.clip(0,255).astype('u1')));s.im.paste(cc,(0,0),cc)
        def guarda(s): o[zona]=np.asarray(s.im)
    g=dict(globals(),L=Li,S=Q,gaussian_filter=G);exec(src[s0:s1],g);exec(f,g);g['adivina'](0,0,0)
    o=np.asarray(Image.fromarray(o.clip(0,255).astype('u1')).resize((448,448),Image.BOX)).astype('f4')
    # las paredes y la puerta se quedan como están
    v=coge(k,36,22,7,7);mu=np.zeros((112,112),bool);mu[:,:1]=mu[:,111:]=1
    mu[96:,32:80]=1;mu[95,32:80]=0;mu[96:105,48:64]=0
    mk=np.repeat(np.repeat(mu,4,0),4,1)[...,None]
    o=np.where(mk,v,o);deja(k,36,22,o)
    # el símbolo de la pared: la estrella de seis puntas en su aro de oro, como en el juego
    v=coge(k,38,19,3,2);N=8;y,x=np.mgrid[:128*N,:192*N].astype('f4');x=(x+.5)/N/4-24;y=(y+.5)/N/4-8;q=np.hypot(x,y)        # en puntos, desde su centro
    O,M_,S_,B_=[np.array(t,'f4') for t in ((173,123,57),(99,57,24),(57,33,16),(239,231,156))]
    b=np.asarray(Image.fromarray(v.clip(0,255).astype('u1')).resize((192*N,128*N),3)).astype('f4')
    def pon(al,col): al=np.clip(al,0,1)[...,None];b[:]=b*(1-al)+np.asarray(col)*al
    bor=lambda d,w=1.:np.clip(d*N*4/w+.5,0,1)
    pon(np.clip(1-(np.hypot(x+.4,y-.8)-7.6)/1.2,0,1)*.55,(8,4,14));pon(bor(8.-q),S_*.6)
    a=np.arctan2(y,x);lu=.5+.5*np.sin(-a+.9)                                     # la luz viene de arriba a la izquierda
    pon(bor(6.6-q),S_*(1+.25*np.clip(-y/6,-1,1))[...,None])
    r=(q-7.15)/.72;pon(bor(.72-np.abs(q-7.15)),(M_*(1-lu[...,None])+O*lu[...,None])*(1-.25*r[...,None]**2));pon(bor(.16-np.abs(q-7.05))*lu**2,B_)
    def tri(s,R):                                                               # distancia al borde de un triángulo de radio R
        d=np.full_like(q,1e9)
        for n in range(3):
            g=np.pi/2*s+np.pi+n*2*np.pi/3;d=np.minimum(d,R/2-(x*np.cos(g)+y*np.sin(g)))
        return d
    for s_ in (1,-1):
        d=tri(s_,6.75);l=.72-np.abs(d-.72);pon(bor(l+.3)*(q<7),S_*.35)
    for s_ in (1,-1):
        d=tri(s_,6.75);l=.66-np.abs(d-.72);t=np.clip(.62-.055*(x+y)+.25*(d-.72),0,1)[...,None];pon(bor(l+.18)*(q<6.9),S_*.5);pon(bor(l)*(q<6.9),M_*(1-t)+(O*.55+B_*.45)*t);pon(bor(.13-np.abs(d-.98))*(q<6.7)*.8,B_)
    for n in range(6): g=n*np.pi/3+np.pi/2;pon(bor(.42-np.hypot(x-5.3*np.cos(g+np.pi/6),y-5.3*np.sin(g+np.pi/6))),O)
    pon(bor(1.15-q),S_*.5);pon(bor(.95-q),O);pon(bor(.35-np.hypot(x+.25,y+.25),3),B_)
    o=b.reshape(128,N,192,N,3).mean((1,3));deja(k,38,19,o)
    # la cortina: se queda la pintada, más lisa, y el remate de arriba sale del dibujo del juego
    q=c[Y0-64:Y0,X0:X0+112];u=np.asarray(Image.fromarray(q.astype('u1')).resize((448,256),3)).astype('f4');u=nitido(suave(u,7,8,2),1.5,.5);v=coge(k,36,18,7,4);yy,xx=np.mgrid[:256,:448].astype('f4')
    fuera=np.clip((np.hypot(yy-96,xx-224)-36)/3,0,1)[...,None];w=np.zeros((256,448,1),'f4');w[18:254]=1;w=G(w,(1.5,0,0));w[:,:4]=w[:,-4:]=0
    v=v*(1-w*fuera)+nitido(suave(v,5,8,1),1.5,.5)*w*fuera
    w=np.zeros((256,448,1),'f4');w[20:61]=1;w=G(w,(2.,0,0));w[:,:4]=w[:,-4:]=0;w=w*fuera
    u*=(1+.22*np.sin(xx*2*np.pi/37+.8*np.sin(xx*.05))*np.clip((60-yy)/20,0,1))[...,None]
    deja(k,36,18,v*(1-w)+u*w)
if __name__=='__main__':
    larga(0x100,17,32,7);corta(0x100,14,37);adivino(0x1F);adivino(0x1A)
    # las caras: manchas limpias y la silueta sin escalones
    for m in (0x100,):
        x,y,w,h=15,33,2,7
        o=coge(k,x-1,y,w+2,h);p=nitido(suave(grande(o)[::2,::2],7,8,2),2.4,.8);p=np.asarray(Image.fromarray(p.astype('u1')).resize((o.shape[1],o.shape[0]),Image.BOX)).astype('f4')
        r=z[y*16:(y+h)*16,(x-1)*16:(x+w+1)*16].astype('f4');r=np.asarray(Image.fromarray(r).resize((o.shape[1],o.shape[0]),3));r=np.clip(G(r,3.2)*6-1.2,0,1)[...,None]
        deja(k,x,y,(o*(1-r)+p*r)[:,64:-64])
    np.save(sys.argv[2]+'.npy',A);pickle.dump((K,F),open(sys.argv[2]+'.pkl','wb'));print('bloques',len(HECHO))
