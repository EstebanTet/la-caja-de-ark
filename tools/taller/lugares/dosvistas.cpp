#include <cstdio>
#include <fstream>
#include <iterator>
#include "light/redrawn.h"
using namespace ark_light;
// dosvistas <rom> <dir> mapas: las dos miradas y tamaños de capa
int main(int n,char**a){std::ifstream f(a[1],std::ios::binary);std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{});ark::Rom r(b.data(),b.size());std::ifstream u(a[3]);for(unsigned m;u>>std::hex>>m;){auto L=Redrawn::load(r,m);Redrawn::Place p;for(int k=0;k<2;k++){if(!Redrawn::draw(L,k,p))continue;char s[200];snprintf(s,200,"%s/%03X.%d",a[2],m,k);std::ofstream(s,std::ios::binary).write((char*)p.looks[k].was.data(),p.looks[k].was.size()*4);}printf("%03X %d %d %d %d\n",m,p.w,p.h,L.w[1],L.h[1]);}}
