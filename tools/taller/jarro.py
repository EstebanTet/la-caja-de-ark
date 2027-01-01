from lanza3 import *
import struct
A=C.addressof(C.c_char.in_dll(c,'_ZN8ark_wide7carriedE'))
getattr(c,'_ZN9ark_wide6countsEb' if 0 else '_ZN8ark_wide6countsEb')(C.c_bool(True))
go(e,0x16,96,372,150,'fuera');e.run(60);e.run(14,'up');e.run(6,'')
for t in range(70): e.run(1,'a' if t<5 else '')
ids=set();kn=0
for d in ('','left','','right','','up','down','left',''):
    for i in range(20):
        if kn: C.memmove(A+1064,struct.pack('<Q',kn),8)
        e.run(1,d);b=C.string_at(A,1081+128);on=b[0];is_,=struct.unpack_from('<Q',b,1056);flip=b[1080]
        if on: kn=is_;ids.add(is_)
    print(d or '-',u(e,0x1000),'on',on,'flip',flip,'quitado del dibujo viejo',sum(b[1081:]),struct.unpack_from('<ff',b,4))
print(len(ids),'dibujo(s)')
# las dos caras, como las pinta el juego y vistas las del jarrón solo
print(struct.unpack_from('<4I',C.string_at(A,1040),16+32*4))
