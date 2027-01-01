// La cinta que corre hacia atrás (app/src/main/cpp/light/tape.h) en el ordenador: ./cinta <ancho> <alto> <imagen.rgba> <segundos> <lado>   deja cinta.ppm
//   g++ -O2 -std=c++17 -I../../app/src/main/cpp cinta.cpp -lEGL -lGLESv2 -o cinta
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <vector>

#include "light/tape.h"

int main(int, char** v) {
  const auto open = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
  EGLDisplay d = open(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
  eglInitialize(d, nullptr, nullptr);
  const int w = std::atoi(v[1]), h = std::atoi(v[2]);
  const EGLint want[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_NONE}, three[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE}, size[] = {EGL_WIDTH, w, EGL_HEIGHT, h, EGL_NONE};
  EGLConfig c;
  EGLint some;
  eglChooseConfig(d, want, &c, 1, &some);
  EGLSurface s = eglCreatePbufferSurface(d, c, size);
  eglMakeCurrent(d, s, s, eglCreateContext(d, c, EGL_NO_CONTEXT, three));
  std::vector<uint8_t> px((size_t)w * h * 4);
  std::ifstream(v[3], std::ios::binary).read((char*)px.data(), px.size());
  GLuint t, f;
  glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D, t);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  glGenFramebuffers(1, &f);
  glBindFramebuffer(GL_FRAMEBUFFER, f);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
  ark_light::Tape tape;
  const bool ok = tape.draw(f, w, h, GL_NEAREST, w, h, (float)std::atof(v[4]), (float)std::atof(v[5]));
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  std::ofstream out("cinta.ppm", std::ios::binary);
  out << "P6 " << w << " " << h << " 255\n";
  for (int y = h; y-- > 0;) for (int x = 0; x < w; ++x) out.write((char*)&px[((size_t)y * w + x) * 4], 3);
  std::printf("%s %x\n", ok ? "bien" : "no puede", glGetError());
}
