import sys;ent=sys.argv[1];sal=sys.argv[2];sys.argv=['x',ent,sal]
exec(open('animos.py').read().split("if __name__")[0])
ch=lambda q:np.stack([q>>s&255 for s in (0,8,16)],-1).astype(np.int32)
fu=lambda p:(p[...,0]>95)&(p[...,0]-p[...,2]>55)&(p[...,0]-p[...,1]>-5)&(p.max(-1)-p.min(-1)>60)
def raw(e,w,h):
    o=np.zeros((h*16,w*16),'u4')
    for x,y,k in e:o[y*16:y*16+16,x*16:x*16+16]=P[k]&0xffffff
    return o
O=[]
for t in objetos():
    E=t[4];w=max(a for a,_,_ in E[0])+1;h=max(b for _,b,_ in E[0])+1;R=np.stack([raw(e,w,h) for e in E]);mv=(R!=R[0]).any(0);f=(fu(ch(R))&mv).any(0)
    if f.sum()>=8: O.append((t,f.sum()/mv.sum()))
if __name__=='__main__':
    print(len(O));R=Image.new('RGB',(2000,1900),(60,0,60));D=ImageDraw.Draw(R);X=Y=alto=0;n=0
    for (m,l,x,y,E),fr in O:
        fs=E[:4];a=[une(e,1,0) for e in fs];b=[une(e,1,1) for e in fs];w=max(i.width for i in a);h=max(i.height for i in a);z=min(1,230/h);w2,h2=int(w*z),int(h*z);tw=len(fs)*(w2+3)+10
        if X+tw>2000: X=0;Y+=alto+4;alto=0
        if Y+2*h2+18>1900: R.save('%s%d.png'%(sal,n));n+=1;R=Image.new('RGB',(2000,1900),(60,0,60));D=ImageDraw.Draw(R);X=Y=alto=0
        D.text((X,Y),'%X %d %d,%d n%d %.1f'%(m,l,x,y,len(E),fr),fill=(255,255,255))
        for j in range(len(fs)): R.paste(a[j].resize((w2,h2)),(X+j*(w2+3),Y+12));R.paste(b[j].resize((w2,h2)),(X+j*(w2+3),Y+14+h2))
        X+=tw;alto=max(alto,2*h2+16)
    R.save('%s%d.png'%(sal,n));print(n+1)
