// hornea <rom> <trozos.lst> <utiles.txt> <estados.bin> <parte> <partes> <salida>: todos los bloques de todos los lugares, pintados
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <unordered_map>
#include "mosaic.h"
#include "tint.h"
#include "light/redrawn.h"
using namespace ark_light;
struct Ficha{uint32_t clave,base;int mapa,mira,x,y;float nota;uint32_t falta,hueco;}; // falta: bit por baldosa; base: de qué bloque quieto viene
struct Hecho{Ficha f;std::vector<uint32_t> px,ctx;};
int main(int,char**a){std::ifstream f(a[1],std::ios::binary);std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{});ark::Rom rom(b.data(),b.size());
 Mosaic M;std::vector<std::string> files;std::vector<int> wide;std::map<int,Redrawn::Place> P;std::ifstream l(a[2]);
 for(std::string s;std::getline(l,s);){std::istringstream i(s);unsigned m;int x,y,w,h,c;std::string file,bad;i>>std::hex>>m>>std::dec>>x>>y>>w>>h>>c>>file>>bad;auto&p=P[m*4+c];if(!p.w)if(!Redrawn::draw(rom.load(m),c==2,p))continue;
  Mosaic::Sheet t{w*2,h*2,std::vector<Mosaic::Tile>(w*h*4)};for(int by=0;by<h;by++)for(int bx=0;bx<w;bx++)if(y+by<p.h&&x+bx<p.w&&bad[by*w+bx]!='1')for(int q=0;q<4;q++)t.tiles[(by*2+(q>>1))*w*2+bx*2+(q&1)]=Mosaic::tile(&p.looks[c==2].was[((size_t)(y+by)*16+(q>>1)*8)*p.w*16+(x+bx)*16+(q&1)*8],p.w*16);
  M.add(t);files.push_back(file);wide.push_back(w*64);}
 P.clear();
 struct St{std::vector<std::pair<int,std::array<uint8_t,32>>> t;};std::map<int,std::pair<int,std::vector<St>>> E;{std::ifstream e(a[4],std::ios::binary);int h[3];while(e.read((char*)h,12)){auto&q=E[h[0]];q.first=h[1];q.second.resize(h[2]);for(auto&s:q.second){int n;e.read((char*)&n,4);s.t.resize(n);for(auto&t:s.t){int i;e.read((char*)&i,4);t.first=i;e.read((char*)t.second.data(),32);}}}}
 std::vector<unsigned> maps;{std::ifstream u(a[3]);for(unsigned m;u>>std::hex>>m;)maps.push_back(m);}
 const int k0=atoi(a[5]),kn=atoi(a[6]);std::unordered_map<uint32_t,Hecho> O;std::map<int,std::vector<uint32_t>> px;
 std::ofstream ex(std::string(a[7])+".mapas");
 const auto lee=[&](const Mosaic::From&q,uint32_t*v){auto&s=px[q.sheet];if(s.empty()){std::ifstream g(files[q.sheet],std::ios::binary|std::ios::ate);s.resize(g.tellg()/4);g.seekg(0);g.read((char*)s.data(),s.size()*4);}for(int z=0;z<1024;z++){int x=z&31,y=z>>5;if(q.turned&1)x=31-x;if(q.turned&2)y=31-y;v[z]=s[(size_t)(q.y*32+y)*wide[q.sheet]+q.x*32+x]|0xff000000;}};
 const auto contexto=[&](const std::vector<uint32_t>&was,int w,int h,int bx,int by){std::vector<uint32_t> c(48*48);for(int y=0;y<48;y++)for(int x=0;x<48;x++){const int X=std::clamp(bx*16-16+x,0,w*16-1),Y=std::clamp(by*16-16+y,0,h*16-1);c[y*48+x]=was[(size_t)Y*w*16+X];}return c;};
 for(size_t im=maps.size()*k0/kn;im<maps.size()*(k0+1)/kn;im++){const int m=maps[im];const auto L=Redrawn::load(rom,m);const auto L2=Redrawn::load(rom,m,[](int){return true;});
  const bool rosa=(L.colors[0]&255)>16||(L.colors[0]>>8&255)>16||(L.colors[0]>>16&255)>16;const int miras=E.count(m)?E[m].first:3;std::set<uint32_t> extra;
  for(int v=0;v<2;v++){const auto&LL=v?L2:L;if(v&&L2.vram==L.vram&&L2.words[0]==L.words[0]&&L2.words[1]==L.words[1]&&L2.blocks[0]==L.blocks[0]&&L2.blocks[1]==L.blocks[1]&&L2.colors==L.colors)continue;
  for(int k=0;k<2;k++){if(!(miras>>k&1))continue;Redrawn::Place p;if(!Redrawn::draw(LL,k,p))continue;const auto&was=p.looks[k].was;const int W=p.w*2;const auto K=Redrawn::keys(was,p.w,p.h);auto S=Mosaic::sheet(was.data(),W,p.h*2,p.w*16);std::vector<uint8_t> hole(S.tiles.size());
   for(size_t i=0;i<S.tiles.size();i++){for(int z=0;z<64;z++)hole[i]|=!(was[(i/W*8+(z>>3))*p.w*16+i%W*8+(z&7)]>>24);if(hole[i]&&rosa)S.tiles[i].is=0;}
   const auto F=M.cover(S);const auto nota=[&](int x,int y){float n=0;for(int q=0;q<4;q++){const int X=x*2+(q&1),Y=y*2+(q>>1);const size_t i=(size_t)Y*W+X;const auto&t=F[i];if(t.sheet<0)continue;n+=t.other?1:2;n+=t.turned?0:.3f;for(int d=0;d<4;d++){const int X2=X+(d==0)-(d==1),Y2=Y+(d==2)-(d==3);if(X2<0||Y2<0||X2>=W||Y2>=p.h*2)continue;const auto&u=F[(size_t)Y2*W+X2];n+=u.sheet==t.sheet&&u.turned==t.turned?.25f:0;}}return n;};
   std::map<std::pair<int,int>,Tinter> G;uint32_t px1[1024];
   const auto colores=[&](const uint32_t*v,const uint32_t*w0,Tinter**T,int nt){uint32_t c[64];double sum[64][4]={};int many=0;for(int z=0;z<1024;z++){const uint32_t k=w0[(z>>7)*p.w*16+((z&31)>>2)]&0xffffff;int j=0;while(j<many&&c[j]!=k)++j;if(j==many)c[many++]=k;for(int e=0;e<3;e++)sum[j][e]+=(v[z]>>8*e&255)/255.;sum[j][3]++;}for(int j=0;j<many;j++){double a[3],b[3];for(int e=0;e<3;e++)a[e]=sum[j][e]/sum[j][3],b[e]=(c[j]>>8*e&255)/255.;for(int t=0;t<nt;t++)T[t]->add(a,b,sum[j][3]);}};
   for(size_t i=0;i<F.size();i++)if(F[i].sheet>=0&&F[i].other){lee(F[i],px1);Tinter*t=&G[{F[i].sheet,F[i].turned}];colores(px1,&was[(i/W*8)*p.w*16+i%W*8],&t,1);}
   std::map<std::pair<int,int>,Tint> GT;for(auto&g:G)GT[g.first]=g.second.near(Tint(),.002);
   for(int by=0;by<p.h;by++)for(int bx=0;bx<p.w;bx++){const uint32_t key=K[by*p.w+bx];if(!key)continue;const float n=nota(bx,by);auto it=O.find(key);if(it!=O.end()&&it->second.f.nota>=n)continue;Hecho&h=O[key];h.f={key,0,m,k+v*2,bx,by,n,0,0};h.px.assign(4096,0);h.ctx.clear();
    for(int q=0;q<4;q++){const size_t i=(size_t)(by*2+(q>>1))*W+bx*2+(q&1);const uint32_t*w0=&was[(i/W*8)*p.w*16+i%W*8];if(hole[i])h.f.hueco|=1<<q;
     if(F[i].sheet<0){bool flat=true;for(int z=1;z<64;z++)flat&=w0[(z>>3)*p.w*16+(z&7)]==w0[0];if(!flat)h.f.falta|=1<<q;for(int z=0;z<1024;z++)px1[z]=w0[0]|0xff000000;}
     else{lee(F[i],px1);if(F[i].other){Tinter t;Tinter*pt=&t;colores(px1,w0,&pt,1);const Tint T=t.near(GT[{F[i].sheet,F[i].turned}],.01);for(auto&c:px1)c=T.of(c);}}
     for(int z=0;z<1024;z++)h.px[((q>>1)*32+(z>>5))*64+(q&1)*32+(z&31)]=px1[z];}
    if(h.f.falta||h.f.hueco)h.ctx=contexto(was,p.w,p.h,bx,by);}
   // lo que se mueve
   if(!v&&E.count(m))for(const auto&s:E[m].second){auto l=L;std::set<int> ch;for(auto&t:s.t)if(memcmp(&l.vram[t.first*32],t.second.data(),32)){memcpy(&l.vram[t.first*32],t.second.data(),32);ch.insert(t.first);}if(ch.empty())continue;
    const auto mm=Redrawn::layers(l,k,l.colors.data());std::vector<int> who;for(int i=0;i<p.w*p.h;i++){bool u=false;for(int c=0;c<=k;c++){const int w=c?mm.w2:mm.w,h=c?mm.h2:mm.h,x=i%p.w,y=i/p.w;if(x>=w||y>=h||!mm.words[c])continue;const uint8_t*at=mm.words[c]+2*(y*w+x),*four=mm.blocks[c]+8*((at[0]|at[1]<<8)&0x1ff);for(int q=0;q<4;q++)u|=ch.count((four[2*q]|four[2*q+1]<<8)&0x3ff);}if(u)who.push_back(i);}
    if(who.empty()||who.size()*2>(size_t)p.w*p.h)continue;Redrawn::Place z;if(!Redrawn::draw(l,k,z))continue;const auto K2=Redrawn::keys(z.looks[k].was,p.w,p.h);
    for(int i:who)if(K2[i]&&K2[i]!=K[i]){extra.insert(K2[i]);if(O.count(K2[i]))continue;Hecho&h=O[K2[i]];h.f={K2[i],K[i],m,k,i%p.w,i/p.w,-1,15,0};h.px.assign(4096,0);h.ctx=contexto(z.looks[k].was,p.w,p.h,i%p.w,i/p.w);auto base=contexto(was,p.w,p.h,i%p.w,i/p.w);h.ctx.insert(h.ctx.end(),base.begin(),base.end());}}
  }}
  ex<<std::hex<<m<<std::dec;for(auto e:extra)ex<<' '<<e;ex<<'\n';if(px.size()>400)px.clear();}
 std::ofstream o(std::string(a[7])+".bloques",std::ios::binary);size_t fa=0,mu=0;for(auto&e:O){auto&h=e.second;const int n=h.ctx.size();o.write((char*)&h.f,sizeof h.f);o.write((char*)&n,4);o.write((char*)h.px.data(),16384);o.write((char*)h.ctx.data(),n*4);fa+=h.f.falta&&h.f.nota>=0;mu+=h.f.nota<0;}
 printf("parte %d: %zu bloques, %zu incompletos, %zu de lo que se mueve\n",k0,O.size(),fa,mu);}
