# la copa de un árbol de otoño, hoja a hoja: racimos redondos, los de arriba sobre los de abajo, con la luz de la izquierda
import numpy as np
from PIL import Image,ImageDraw
RAMPA=np.array([(62,22,12),(104,42,15),(146,68,18),(184,100,24),(216,138,36),(240,178,62),(253,212,104),(255,236,160)],float)
def color(t): t=np.clip(t,0,1)*(len(RAMPA)-1);i=min(int(t),len(RAMPA)-2);return RAMPA[i]*(1-t+i)+RAMPA[i+1]*(t-i)
LOB=[(74,222,25),(120,224,24),(97,226,24),(36,192,29),(156,194,29),(66,202,33),(128,204,33),(96,194,34),(30,154,27),(162,151,27),(52,166,33),(140,164,34),(98,158,37),(40,118,27),(152,115,28),(70,128,33),(124,126,34),(68,92,28),(126,91,27),(96,84,35)]
def copa(semilla=5,S=4,w=192,h=384,LOB=LOB,limite=True):
    r=np.random.default_rng(semilla);im=Image.new('RGBA',(w*S,h*S));d=ImageDraw.Draw(im);y0=min(b-c for a,b,c in LOB);y1=max(b+c for a,b,c in LOB)
    def hoja(x,y,a,l,g):
        u=np.linspace(0,1,7);k=np.sin(u*np.pi)**.8*g*(1-.25*u);c,s=np.cos(a),np.sin(a);f=r.uniform(-.15,.15)*l;e=np.sin(u*np.pi)*f
        P=[(u_*l-l/2,k_+e_) for u_,k_,e_ in zip(u,k,e)]+[(u_*l-l/2,-k_+e_) for u_,k_,e_ in zip(u[::-1],k[::-1],e[::-1])];return [((x+p*c-q*s)*S,(y+p*s+q*c)*S) for p,q in P]
    for cx,cy,R in LOB:
        H=[];n=int(R*R*np.pi/22)
        for i in range(n):
            q=np.sqrt((i+.5)/n);t=i*2.39996+r.uniform(-.3,.3);ro=R*q*r.uniform(.9,1.06)-5*q;x,y=cx+ro*np.cos(t),cy+ro*np.sin(t)*.96
            an=np.arctan2((y-cy)+R*.35,x-cx)+r.uniform(-.55,.55);H.append((y+r.uniform(-4,4)-(1-q)*R*.5,x,y,an,r.uniform(10,15),r.uniform(2.7,4.1),q))
        H.sort(reverse=True);H=[(x,y,a,l,g,q,hoja(x,y,a,l,g)) for _,x,y,a,l,g,q in H]
        for *_,P in H: d.line(P+P[:2],fill=(84,36,14,255),width=int(2.2*S),joint='curve');d.polygon(P,fill=(84,36,14,255))
        for x,y,a,l,g,q,P in H:
            nx,ny=(x-cx)/R,(y-cy)/R;L=.50-.34*ny-.14*nx+.10*(1-q);L+=.34*(.45-(y-y0)/(y1-y0));L+=r.normal(0,.085)
            c=color(L);b=color(L-.20);d.polygon(P,fill=tuple(int(v) for v in c)+(255,));d.line(P[6:]+P[:1],fill=tuple(int(v) for v in b)+(255,),width=max(1,int(.8*S)))
            if r.random()<.30: m=len(P)//2;d.line([P[0],((P[3][0]+P[-4][0])/2,(P[3][1]+P[-4][1])/2)],fill=tuple(int(v) for v in b)+(255,),width=max(1,int(.6*S)))
    from PIL import ImageFilter
    m=im.split()[3].filter(ImageFilter.MaxFilter(2*int(1.9*S)+1)).filter(ImageFilter.GaussianBlur(S*.5));z=Image.new('RGBA',im.size,(44,20,10,0));z.putalpha(m);z.alpha_composite(im);im=z
    a=np.asarray(im.resize((w,h),Image.LANCZOS)).astype(np.float32);al=a[...,3]/255
    if limite: yy,xx=np.mgrid[:h,:w];al=al*((yy>=64)|((xx>=64)&(xx<128)));al[:33]=0
    return a[...,:3],al
if __name__=='__main__':
    R=Image.new('RGB',(192*3*2,256*2),(128,150,58))
    for n in range(3):
        c,al=copa(5+n);z=Image.fromarray(np.dstack([c,al*255]).clip(0,255).astype('u1')).crop((0,20,192,276)).resize((384,512),3);R.paste(z.convert('RGB'),(n*384,0),z.split()[3])
    R.save('q.png')
