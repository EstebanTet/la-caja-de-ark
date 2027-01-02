// shader_output.cpp for the computer: the app's own drawing (light/), with Mesa and without a window. What is seen goes to
// the file of ARK_WINDOW, as android.cpp does it.
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>

#include "light/light_gl.h"
#include "shaders/shader_output.h"

namespace dsnes_shader {
namespace {
std::mutex g_mutex;
std::condition_variable& g_more = *new std::condition_variable;  // its thread does not end
std::vector<uint32_t> g_picture;
unsigned g_w = 0, g_h = 0;
ark_light::Moment g_next, g_moment;
bool g_new = false, g_owns = false;
std::string g_preset;
ark_light::Light::Sheets g_sheets, g_guises;
ark_light::Light::Arts g_arts;

void work() {
  const auto open = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
  EGLDisplay display = open(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
  eglInitialize(display, nullptr, nullptr);
  const EGLint want[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_NONE}, three[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
  EGLConfig config;
  EGLint some;
  eglChooseConfig(display, want, &config, 1, &some);
  eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, eglCreateContext(display, config, EGL_NO_CONTEXT, three));
  const int w = 1280, h = 720;
  GLuint texture, buffer;
  glGenTextures(1, &texture);
  glBindTexture(GL_TEXTURE_2D, texture);
  glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
  glGenFramebuffers(1, &buffer);
  glBindFramebuffer(GL_FRAMEBUFFER, buffer);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
  ark_light::Light light;
  bool given = false;
  std::vector<uint32_t> picture, out((size_t)w * h);
  const auto start = std::chrono::steady_clock::now();
  const double fast = std::getenv("ARK_CLOCK") ? std::atof(std::getenv("ARK_CLOCK")) : 1;
  for (;;) {
    ark_light::Moment moment;
    unsigned pw, ph;
    bool lit;
    {
      std::unique_lock<std::mutex> lock(g_mutex);
      g_more.wait(lock, [] { return g_new; });
      g_new = false;
      picture = g_picture, moment = g_next, pw = g_w, ph = g_h, lit = g_preset == "@light";
      if (!given && g_sheets) light.sheets(g_sheets);
      if (!given && g_guises) light.guises(g_guises);
      if (!given && g_arts) light.arts(g_arts);
    }
    light.take(picture.data(), pw, ph, moment, lit);
    // By the clock, as on the console: with Mesa there are few pictures a second. ARK_CLOCK=20 goes that many times as fast.
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    light.draw(1, false, lit, seconds * fast, buffer, w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, buffer);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, out.data());
    const char* name = std::getenv("ARK_WINDOW");
    if (!name) continue;
    const std::string temp = std::string(name) + ".new";
    if (FILE* f = std::fopen(temp.c_str(), "wb")) {
      const int size[2] = {w, h};
      std::fwrite(size, 4, 2, f);
      std::fwrite(out.data(), 4, out.size(), f);
      std::fclose(f);
      std::rename(temp.c_str(), name);
    }
  }
}
}  // namespace

bool available() { return false; }
void setPreset(const std::string& path) { std::lock_guard<std::mutex> lock(g_mutex); g_preset = path; }
bool presetSet() { std::lock_guard<std::mutex> lock(g_mutex); return !g_preset.empty(); }
bool setWindow(ANativeWindow* window) {
  g_owns = window && presetSet();
  static std::once_flag once;
  if (g_owns) std::call_once(once, [] { std::thread(work).detach(); });
  return g_owns;
}
bool ownsWindow() { return g_owns; }
void tell(const ark_light::Moment& moment) { g_moment = moment; }
bool wantsTags() { std::lock_guard<std::mutex> lock(g_mutex); return !g_preset.empty() && g_preset[0] == '@'; }
void setSmooth(bool) {}
void setTape(float) {}
void setSheets(ark_light::Light::Sheets from) { std::lock_guard<std::mutex> lock(g_mutex); g_sheets = std::move(from); }
void setGuises(ark_light::Light::Sheets from) { std::lock_guard<std::mutex> lock(g_mutex); g_guises = std::move(from); }
void setArts(ark_light::Light::Arts from) { std::lock_guard<std::mutex> lock(g_mutex); g_arts = std::move(from); }
bool tooMuch() { return false; }
int lost() { return -1; }
void submit(const uint32_t* rgba, unsigned width, unsigned height, size_t stride) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_picture.resize((size_t)width * height);
  for (unsigned y = 0; y < height; ++y) std::copy(rgba + y * stride, rgba + y * stride + width, g_picture.begin() + (size_t)y * width);
  // a cut that nobody has seen yet still counts
  const bool cut = g_new && g_next.cut;
  g_w = width, g_h = height, g_next = g_moment, g_next.cut |= cut, g_new = true;
  g_more.notify_one();
}
bool setBottomWindow(ANativeWindow*) { return false; }
void submitBottom(AHardwareBuffer*) {}
}  // namespace dsnes_shader
