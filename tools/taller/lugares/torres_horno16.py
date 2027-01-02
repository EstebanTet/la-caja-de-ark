from ven import *
N={}
for g in ('t2','t3','t4','ab','se'): N.update(pickle.load(open('../torre2/z-%s.pkl'%g,'rb')))
B=np.load('fin15.npy')
for v,r in N.items(): B[I[v]]=r
np.save('fin16.npy',B);import shutil;shutil.copy('fin15.pkl','fin16.pkl');print(len(N),B.shape)
