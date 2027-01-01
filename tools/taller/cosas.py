# cosas.py: lo que no es nadie (estatuas, puertas, cadenas, puentes, pilares...) y todavía no ha repintado nadie: sin tramado, a x4
import sys,pickle,numpy as np
sys.path.insert(0,'../lugares')
import os;_d=os.getcwd();os.chdir('../lugares')
import fachada as FA
os.chdir(_d)
from atlasg import rd,pat
CONJ=[3,137,186,195,196,197,199,204,205,206,207,208,209]   # las demás llevan en el cartucho otros colores que los que se ven
# la puerta de la torre: en el cartucho va gris, y el juego la enseña con los colores 4 del lugar
GRIS=[0x9c63b5]+[int(x,16) for x in [l.split() for l in open('pals.txt')][186][2:]]
AZUL=[tuple(v*255//31 for v in c) for c in [(21,14,21),(2,2,2),(2,4,8),(6,5,7),(4,6,11),(5,8,13),(8,10,16),(14,16,17),(26,30,29),(2,3,5),(3,6,9),(6,7,13),(8,10,13),(9,14,15),(31,31,31),(18,21,23)]]
def vista(id): return id.startswith('186_') and not id.startswith('186_0_')   # pintada como se ve
def azul(rgb,op):
    g=np.array([[v&255,v>>8&255,v>>16&255] for v in GRIS[1:]]);i=np.abs(rgb[...,None,:].astype(int)-g).sum(-1).argmin(-1);return np.where(op[...,None],np.array(AZUL[1:])[i],0)
def cara(q,rgb,op):   # la cara de la puerta: de metal liso, redonda y con su aro
    from scipy.ndimage import gaussian_filter as G
    cod=np.where(op,rgb[...,0].astype('u4')|rgb[...,1].astype('u4')<<8|rgb[...,2].astype('u4')<<16|1<<24,0).astype('u4');e=FA.B.epx(FA.B.epx(cod));o=(e>>24>0).astype(float)
    col=np.stack([e>>t&255 for t in (0,8,16)],-1).astype(float)
    def suave(s): w=np.maximum(G(o,s),1e-3);return np.stack([G(col[...,t]*o,s) for t in range(3)],-1)/w[...,None]
    f=suave(1.5);b=suave(2.6);y,x=np.mgrid[0:e.shape[0],0:e.shape[1]]/4+.125
    # de cerca, los ojos y la boca, con su forma; lo demás, sin puntos
    d=np.exp(-((y-4-25)/12)**4)*np.exp(-((x-4-16)/13.5)**4);c=b+(f-b)*d[...,None];g=suave(5);c=c+(c-g)*.35
    r=np.hypot((x-4-16)/15.9,(y-4-25.2)/22.6);ar=lambda a,k:np.clip((r-a)/k+.5,0,1)
    lz=np.clip(.75-.45*(y-4-25)/23+.25*np.cos(6*np.arctan2(y-29,x-20)),.3,1.3)[...,None];aro=np.array([92,138,158.])*lz
    c=c*(1-.55*(ar(.86,.03)*(1-ar(.905,.03)))[...,None]);k=ar(.905,.02)[...,None];c=c*(1-k)+aro*k;k=ar(.975,.02)[...,None];c=c*(1-k*.7)
    al=1-ar(.995,.025);pomo=np.clip((3-np.abs(x-4-16))*4,0,1)*(y<4+4)*(y>=4);al=np.maximum(al,pomo*np.clip(G(o,1)*2-.5,0,1));p=(pomo*(r>.96))[...,None];c=c*(1-p)+f*p
    return c.clip(0,255),al
def hazlas(ya):
    de={};F=[];T={};P=[]
    for h,a in rd('es'):
        if h[0] not in CONJ: continue
        ys,xs=np.where(a!=0)
        if not len(ys): continue
        c=a[ys.min():ys.max()+1,xs.min():xs.max()+1];A,B=pat(c),pat(c[:,::-1]);k=min(A,B);id='%d_%d_%d'%tuple(h[:3])
        if k not in de:
            de[k]=(id,A==k,A==B)
            if id not in ya:
                M=4;q=np.pad(c,M);op=q!=0;rgb=np.stack([q>>s&255 for s in (0,8,16)],-1)
                if vista(id): rgb=azul(rgb,op)
                C,al=cara(q,rgb,op) if id.startswith('186_4_') else FA.grande(rgb,op,None);o=np.dstack([C,al*255]);o[al<.05]=0;o=o.round().clip(0,255).astype('u1')
                yy,xx=np.where(o[...,3]>0);b=xx.min(),yy.min(),xx.max()+1,yy.max()+1
                F.append((id,int(b[0])-M*4,int(b[1])-M*4,o[b[1]:b[3],b[0]:b[2]]));T[id]=c.shape[::-1]
        r=de[k]
        if r[0] in T: P.append((h[0],h[3],r[0],0 if A==B else int((A==k)!=r[1]),int(xs.min())+h[4]-h[6],int(ys.min())+h[5]-h[7],h[8]))
    return F,T,P
if __name__=='__main__':
    from atlasg import ids,pasos
    F,T,P=hazlas({p[2] for p in pasos});print(len(F),len(P))
    from PIL import Image,ImageDraw
    Z=Image.new('RGBA',(1900,2600),(40,60,70,255));d=ImageDraw.Draw(Z);x=y=alto=0;v={}
    for id,l,t,o in F:
        s=id.split('_')[0];v[s]=v.get(s,0)+1
        if v[s]>2: continue
        im=Image.fromarray(o);im=im.resize((max(1,im.width//2),max(1,im.height//2)),3)
        if x+im.width>1900: x=0;y+=alto+12;alto=0
        Z.alpha_composite(im,(x,y+10)) if y+10<2600 else 0;d.text((x,y),id,fill=(255,255,255));x+=max(40,im.width)+6;alto=max(alto,im.height)
    Z.convert('RGB').save('q.png')
