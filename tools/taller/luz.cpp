// La luz y el aumento (app/src/main/cpp/light) en el ordenador, sin consola: con Mesa, que lo dibuja con el procesador.
//   g++ -O2 -std=c++17 -I../../app/src/main/cpp luz.cpp -lEGL -lGLESv2 -o luz
//   ./luz <0 solo aumentar | 1 con luz> <ancho> <alto> <escena.raw>...      deja <escena.raw>.ppm
// escena.raw: ancho y alto (4 bytes cada uno) y R, G, B y la marca de cada punto (wide/wide.h). Avisa de los programas que no compilan.
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>

#include "light/light_gl.h"
#include "light/painter.h"
#include "light/things.h"

using namespace ark_light;

int main(int n, char** v) {
  if (n < 5) return 2;
  const auto open = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
  EGLDisplay display = open(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
  eglInitialize(display, nullptr, nullptr);
  const EGLint want[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_NONE}, three[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
  EGLConfig config;
  EGLint some;
  eglChooseConfig(display, want, &config, 1, &some);
  eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, eglCreateContext(display, config, EGL_NO_CONTEXT, three));
  for (const char* t : {kTwice, kDrawn, kBetween, kAsItIs, kGlowing, kLess, kSoft, kPools, kLit, kRuns, kEnd, kPlain, kSaid, kOverSaid, kDressed, kGuise, kPlate}) {
    const std::string s = std::string(kHead) + t;
    const char* c = s.c_str();
    const GLuint shader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(shader, 1, &c, nullptr);
    glCompileShader(shader);
    char what[2000] = "";
    glGetShaderInfoLog(shader, sizeof what, nullptr, what);
    if (*what) std::puts(what);
  }
  const bool lit = std::atoi(v[1]);
  const int w = std::atoi(v[2]), h = std::atoi(v[3]);
  GLuint texture, buffer;
  glGenTextures(1, &texture);
  glBindTexture(GL_TEXTURE_2D, texture);
  glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
  glGenFramebuffers(1, &buffer);
  glBindFramebuffer(GL_FRAMEBUFFER, buffer);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
  Light light;
  // Las láminas vueltas a dibujar: ARK_LAMINAS=<rom>,<lugares.bin>,<bloques 0 en RGBA de 1152x1152>,<bloques 1>...
  Painter painter([](const std::vector<uint8_t>& name) {
    std::ifstream in(std::string(name.begin(), name.end()), std::ios::binary | std::ios::ate);
    std::vector<uint32_t> points((size_t)in.tellg() / 4);
    in.seekg(0).read((char*)points.data(), points.size() * 4);
    return points;
  });
  std::string rom;
  std::vector<std::string> painted;
  const auto file = [](const std::string& name) {
    std::ifstream in(name, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), {});
  };
  if (const char* a = std::getenv("ARK_LAMINAS")) {
    std::stringstream all(a);
    std::string keys;
    std::getline(all, rom, ',');
    std::getline(all, keys, ',');
    for (std::string s; std::getline(all, s, ',');) painted.push_back(s);
    rom = file(rom), keys = file(keys);
    std::vector<std::vector<uint8_t>> names;
    for (const auto& p : painted) names.emplace_back(p.begin(), p.end());
    painter.sheets({(const uint32_t*)keys.data(), (const uint32_t*)keys.data() + keys.size() / 4}, names);
    painter.cartridge((const uint8_t*)rom.data(), rom.size());
    light.sheets([&](int i) { return painter.sheet(i); });
  }
  if (const char* a = std::getenv("ARK_HEROE")) {
    std::vector<std::string> names;
    std::stringstream all(a);
    for (std::string s; std::getline(all, s, ',');) names.push_back(s);
    light.guises([names, file](int i) -> std::shared_ptr<const std::vector<uint32_t>> {
      if (i >= (int)names.size() || names[i].empty()) return nullptr;
      const std::string b = file(names[i]);
      return std::make_shared<const std::vector<uint32_t>>((const uint32_t*)b.data(), (const uint32_t*)b.data() + b.size() / 4);
    });
  }
  if (const char* a = std::getenv("ARK_INTRO")) {  // carpeta con a01.raw...: ancho, alto y los puntos ya multiplicados por su alfa
    light.arts([file, a](int i) -> std::shared_ptr<const Over> {
      char name[16];
      std::snprintf(name, sizeof name, "/a%02d.raw", i);
      const std::string b = file(std::string(a) + name);
      if (b.size() < 8) return nullptr;
      auto o = std::make_shared<Over>();
      o->w = ((const int*)b.data())[0], o->h = ((const int*)b.data())[1];
      o->points.assign((const uint32_t*)b.data() + 2, (const uint32_t*)(b.data() + b.size()));
      return o;
    });
  }
  if (!light.ready()) return 1;
  for (int i = 4; i < n; ++i) {
    std::ifstream in(v[i], std::ios::binary);
    const std::vector<char> raw((std::istreambuf_iterator<char>(in)), {});
    if (raw.size() < 8) return 1;
    const unsigned* size = reinterpret_cast<const unsigned*>(raw.data());
    Moment m;
    m.cut = true;
    m.heroX = .5f;
    m.heroY = .57f;
    std::ifstream said(std::string(v[i]) + ".letras", std::ios::binary);  // ancho, alto, x, y, ancho y alto en partes de la imagen, y los puntos
    if (said) {
      Words& s = m.words;
      said.read(reinterpret_cast<char*>(&s.w), 8);
      said.read(reinterpret_cast<char*>(&s.x), 16);
      s.points.resize((size_t)s.w * s.h);
      said.read(reinterpret_cast<char*>(s.points.data()), s.points.size() * 4);
      std::vector<uint32_t> over(s.points.size() * 16);  // y si hay más, las letras de otro tipo, a cuatro puntos por cada uno
      if (said.read(reinterpret_cast<char*>(over.data()), over.size() * 4)) s.over = std::make_shared<const std::vector<uint32_t>>(std::move(over));
    }
    std::ifstream things(std::string(v[i]) + ".cosas");  // qué lámina de ARK_HEROE, y número, x e y de cada cosa de la caja
    if (int sheet; things >> sheet) for (int id, x, y; things >> id >> x >> y;) if (auto g = Things::guise(id, sheet, x, y, 1, size[0], size[1])) m.guises.push_back(g);
    std::ifstream glows(std::string(v[i]) + ".luces");  // x, y y clase de cada bloque que da luz
    for (int x, y, what; glows >> x >> y >> what;) m.glows.push_back({(int16_t)x, (int16_t)y, (uint8_t)what});
    if (std::ifstream his(std::string(v[i]) + ".ark", std::ios::binary); his) {  // los vueltos a dibujar, los de detrás primero: lo que hay en Guise, y ARK_HEROE=<lámina 0 en RGBA>,<lámina 1>...
      for (int is[14]; his.read(reinterpret_cast<char*>(is), sizeof is);) {
      auto g = std::make_shared<Guise>();
      his.read(reinterpret_cast<char*>(g->gain), 12);
      his.read(reinterpret_cast<char*>(g->add), 12);
      g->other = is[9];
      if (g->other) his.read(reinterpret_cast<char*>(g->painted), 180), his.read(reinterpret_cast<char*>(g->wears), 180);
      int armed = 0;
      his.read(reinterpret_cast<char*>(&armed), 4), g->armed = armed;
      if (armed) his.read(reinterpret_cast<char*>(g->arm), 96);
      g->sheet = is[0], g->from[0] = is[1], g->from[1] = is[2], g->w = is[3], g->h = is[4], g->x = is[5], g->y = is[6];
      g->mirrored = is[7], g->less = is[8], g->left = is[10], g->top = is[11], g->columns = is[12], g->rows = is[13];
      g->seen.resize((size_t)g->columns * g->rows);
      g->covers.resize(g->seen.size());
      his.read(reinterpret_cast<char*>(g->seen.data()), g->seen.size() * 4);
      g->how.resize(g->seen.size());
      his.read(reinterpret_cast<char*>(g->how.data()), g->how.size() * 4);
      his.read(reinterpret_cast<char*>(g->covers.data()), g->covers.size());
      m.guises.push_back(g);
      }
    }
    if (std::ifstream blows(std::string(v[i]) + ".golpes", std::ios::binary); blows) {  // cuántos, y de cada uno cifra, x, y; y las diez cifras
      auto o = std::make_shared<Over>();
      o->w = 160, o->h = 16;
      o->points.resize(160 * 16 * 16);
      int many = 0;
      blows.read(reinterpret_cast<char*>(&many), 4);
      for (int k = 0; k < many; ++k) {
        int is[3];
        blows.read(reinterpret_cast<char*>(is), sizeof is);
        m.hits.push_back({o, is[0], (float)is[1], (float)is[2], 0, 0});
      }
      blows.read(reinterpret_cast<char*>(o->points.data()), o->points.size() * 4);
    }
    if (std::ifstream name(std::string(v[i]) + ".rotulo", std::ios::binary); name) {  // cuántas letras se ven y cuántas hay en la fila, de cada una x, y, cuál es, y la fila (ark_caption.h)
      int many = 0, all = 0;
      name.read(reinterpret_cast<char*>(&many), 4);
      name.read(reinterpret_cast<char*>(&all), 4);
      std::vector<float> at((size_t)many * 3);
      name.read(reinterpret_cast<char*>(at.data()), many * 12);
      auto o = std::make_shared<Over>();
      o->w = all * 24, o->h = 28;
      o->points.resize((size_t)o->w * o->h * 16);
      name.read(reinterpret_cast<char*>(o->points.data()), o->points.size() * 4);
      for (int k = 0; k < many; ++k) {
        Hit one;
        one.ten = o, one.what = (int)at[3 * k + 2], one.many = all, one.left = 4, one.top = 6, one.x = at[3 * k], one.y = at[3 * k + 1];
        m.hits.push_back(one);
      }
    }
    if (std::ifstream falls(std::string(v[i]) + ".caidas"); falls) {  // x, y y medio ancho de cada sombra de quien está en el aire
      for (Fall f; falls >> f.x >> f.y >> f.wide;) m.falls.push_back(f);
    }
    if (std::ifstream goes(std::string(v[i]) + ".carrete", std::ios::binary); goes) {  // cuántas, cuadrícula y onda, y las Plate como están
      auto r = std::make_shared<Reel>();
      int is[4];
      goes.read(reinterpret_cast<char*>(is), sizeof is);
      r->left = is[0], r->plates.resize(is[1]), r->grid.resize(is[2]), r->wave.resize(is[3]);
      goes.read(reinterpret_cast<char*>(r->plates.data()), is[1] * sizeof(Plate));
      goes.read(reinterpret_cast<char*>(r->grid.data()), is[2] * 4);
      goes.read(reinterpret_cast<char*>(r->wave.data()), is[3] * 4);
      m.reel = r, m.flat = true;
    }
    const std::pair<const char*, std::shared_ptr<const Over>*> kOvers[] = {{".cifras", &m.marks}, {".titulo", &m.title}, {".pluma", &m.quill}, {".tablero", &m.board}};
    for (const auto& [end, to] : kOvers) if (std::ifstream marks(std::string(v[i]) + end, std::ios::binary); marks) {  // x, y, ancho y alto, y sus puntos (ark_count.h)
      auto o = std::make_shared<Over>();
      int is[4];
      marks.read(reinterpret_cast<char*>(is), sizeof is);
      o->x = is[0], o->y = is[1], o->w = is[2], o->h = is[3];
      o->points.resize((size_t)o->w * o->h * 16);
      marks.read(reinterpret_cast<char*>(o->points.data()), o->points.size() * 4);
      *to = o;
    }
    std::ifstream place(std::string(v[i]) + ".sitio");  // mapa y punto del mapa que se ve arriba a la izquierda
    if (int map, left, top; !painted.empty() && place >> map >> left >> top) {
      std::vector<Redrawn::From> seen{{left, top}, {left, top - 1}, {left, top + 1}};
      if (int l, t; place >> l >> t) seen.push_back({l, t}), seen.push_back({l, t - 1});  // y dónde estaba en el cuadro de antes
      static const std::vector<uint8_t> nothing(0x2000);
      static Follow follow;
      auto at = painter.at(map, false, nothing.data());
      for (; !at; at = painter.at(map, false, nothing.data())) std::this_thread::sleep_for(std::chrono::milliseconds(2));
      // Lo que se mueve en el sitio: los 64 KB de los dibujos y los 128 primeros colores de la consola.
      if (const std::string now = file(std::string(v[i]) + ".vivo"); map != Redrawn::kBox && now.size() >= 65792) at = painter.living(at, (const uint8_t*)now.data(), (const uint16_t*)&now[65536], now.size() >= 65792 + 0x20000 ? (const uint8_t*)&now[65792] : nullptr);  // y los 128 KB de la memoria
      m.dress = follow.dress(at, reinterpret_cast<const uint32_t*>(&raw[8]), size[0], size[1], seen);
      std::printf("mapa %x: %zu bloques, %s %x, %d en pantalla\n", map, at->blocks.size(), m.dress ? "se cambia" : "se queda", m.dress ? m.dress->place : 0, m.dress ? (int)std::count(m.dress->blocks.begin(), m.dress->blocks.end(), 1) : 0);
    }
    if (std::ifstream veil(std::string(v[i]) + ".velo", std::ios::binary); veil) {  // si quita, seis medidas (moment.h) y los puntos
      auto z = std::make_shared<Haze>();
      int less = 0;
      veil.read(reinterpret_cast<char*>(&less), 4);
      veil.read(reinterpret_cast<char*>(z->off), 8), veil.read(reinterpret_cast<char*>(z->v), 8), veil.read(reinterpret_cast<char*>(z->w0), 8);
      z->w = size[0], z->h = size[1], z->less = less;
      z->points.resize((size_t)size[0] * size[1]);
      veil.read(reinterpret_cast<char*>(z->points.data()), z->points.size() * 4);
      m.haze = z;
    }
    float part = 1;
    if (std::ifstream goes(std::string(v[i]) + ".va"); goes) {  // qué parte del camino, el fondo que se pisa y lo que va cada uno, ahora y antes
      goes >> part >> m.floor;
      for (auto& g : {&m.ground, &m.groundWas}) for (auto& b : *g) for (int& c : b) goes >> c;
      m.moves = true, m.cut = false;
      m.actors.assign((size_t)size[0] * size[1] * 4, 0);
    }
    light.take(reinterpret_cast<const uint32_t*>(&raw[8]), size[0], size[1], m, lit);
    light.draw(part, m.moves, lit, 12.5, buffer, w, h);
    std::vector<uint32_t> out((size_t)w * h);
    glBindFramebuffer(GL_FRAMEBUFFER, buffer);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, out.data());
    std::ofstream to(std::string(v[i]) + ".ppm", std::ios::binary);
    to << "P6 " << w << ' ' << h << " 255\n";
    for (uint32_t c : out) to.write(reinterpret_cast<const char*>(&c), 3);
    std::printf("%s %x\n", v[i], glGetError());
  }
}
