from ven import *
import subprocess
from multiprocessing import Pool
from scipy.ndimage import gaussian_filter as GF,zoom
from kuwa import suave,nitido
U='/tmp/claude-0/-home-user-El-tesoro-de-los-Rudras/90032bb7-8ce3-5387-9380-923b9c0b860c/images/%d.jpg'
R=pickle.load(open('../torre2/eleg2.pkl','rb'))
def agr(a,n):
    a=np.pad(a,((8,8),(8,8),(0,0)),'edge');h,w=a.shape[:2];f='../torre2/_%s'%n
    open(f,'wb').write(np.array([w,h],'<i4').tobytes()+np.dstack([a.astype('u1'),np.full((h,w),255,'u1')]).tobytes());subprocess.check_call(['./agr',f,f+'o']);return np.fromfile(f+'o','u1').reshape(h*4,w*4,4)[32:-32,32:-32,:3].astype(float)
def sal(t):
    k,n=t;o,cur=R[k][4],R[k][5].astype(float);im=Image.open(U%n).convert('RGB')
    g=np.asarray(im.resize((1920,1536),3)).astype(float)          # 12 por punto
    c=g.reshape(128,12,160,12,3).transpose(0,2,1,3,4)[:,:,3:9,3:9];v=c.std((2,3)).mean(-1);d=np.abs(c.mean((2,3))-o).mean(-1)
    K=np.clip((GF(v,.7)-1.6)/2.2,0,1);K=np.maximum(K,np.clip((GF(d,.7)-12)/12,0,1))
    M=np.clip(GF(np.kron(K,np.ones((4,4))),2),0,1)[...,None]
    G4=np.asarray(im.resize((640,512),1)).astype(float);G4=nitido(suave(G4,2,8),.9,.8)
    N=nitido(suave(agr(o,k),4),1.2,.6)
    return [np.kron(o,np.ones((4,4,1))),cur,N,G4*M+N*(1-M),np.repeat(M*255,3,2)]
if __name__=='__main__':
    with Pool(4) as p: S=p.map(sal,[(0,64),(2,65),(4,66),(6,67),(7,68)],1)
    pickle.dump(S,open('../torre2/salva.pkl','wb'))
    for i,s in enumerate(S):
        im=Image.new('RGB',(1930,1030))
        for j,a in enumerate(s+[S[i][3][:256,:320].repeat(2,0).repeat(2,1)]): im.paste(Image.fromarray(a.clip(0,255).astype('u1')),(j%3*645,j//3*516))
        im.save('../torre2/s%d.png'%i)
