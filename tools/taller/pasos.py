from lanza3 import *
A='/home/user/la-caja-de-ark/app/src/main/assets/'
b=open(A+'heroe/ark.bin','rb').read();print(b[:8])
S=[Image.open(A+'heroe/ark-%d.webp'%i).convert('RGBA') for i in (0,1)]
carga();e.run(10);go(e,0x103,300,420,100,'fuera');P={}
for d in ('down','up','left'):
    e.run(70,d)
    for i in range(70):
        e.run(1,d)
        for z in quien():
            if z[0]==-1: P.setdefault(d,{})[z[2]]=z[5:9]
    e.run(8)
    for z in quien():
        if z[0]==-1: P[d]['q']=(z[2],)+z[5:9]
print(P)
n=struct.unpack_from('<H',b,4)[0];fig=[struct.unpack_from('<HHHHHhhH',b,8+16*i) for i in range(112)]
R=Image.new('RGBA',(7*96,3*144))
for r,d in enumerate(('down','up','left')):
    L=[P[d]['q']]+[(k,)+P[d][k] for k in sorted(k for k in P[d] if k!='q' and k>=94)];print(d,[l[0] for l in L])
    for i,(k,x,y,w,h) in enumerate(L[:7]):
        s,fx,fy,fw,fh=fig[k][:5];assert abs(fw/4-w)<=1 and abs(fh/4-h)<=1,(fig[k],w,h)
        R.paste(S[s].crop((fx,fy,fx+fw,fy+fh)),(i*96+(x-128+12)*4,r*144+(y+h-111+36)*4-fh))
R.save('pasos.png');Z=Image.new('RGB',R.size,(190,170,120));Z.paste(R,(0,0),R);Z.save('q.png')
