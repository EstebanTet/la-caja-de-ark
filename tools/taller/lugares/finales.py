# finales.py <liso> <fin>: lo ultimo de todo: el pez que otro retoque borraba y las balanzas inclinadas
import sys,pickle,numpy as np
a,b,pix=sys.argv[1:4];sys.argv=['x','x','x',pix]
exec(open('peces.py').read().split("if __name__")[0]);import balanza
T=np.load(a+'.npy');Q,F=pickle.load(open(a+'.pkl','rb'));I={k:i for i,k in enumerate(Q)}
for j in range(2):
    t=[I[int(v)] for v in claves(P[8,j].reshape(32,16))[:,0]];p=pinta(8,np.vstack([T[t[0],...,:3],T[t[1],...,:3]]).astype(np.float32))
    for h in (0,1): T[t[h],...,:3]=p[h*64:h*64+64]
Image.fromarray(p).resize((256,512)).save('pzf.png')
balanza.hazlo(T)
np.save(b+'.npy',T);pickle.dump((Q,F),open(b+'.pkl','wb'))
