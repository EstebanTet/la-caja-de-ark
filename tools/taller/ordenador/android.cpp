// The window that the emulator draws on: one picture, written to the file of ARK_WINDOW (width, height and RGBX) every time.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "android/native_window_jni.h"

struct ANativeWindow {
  int32_t w = 0, h = 0;
  std::vector<uint32_t> dots;
};
static ANativeWindow g_only;

int32_t ANativeWindow_setBuffersGeometry(ANativeWindow* n, int32_t w, int32_t h, int32_t) {
  n->w = w;
  n->h = h;
  n->dots.assign((size_t)w * h, 0);
  return 0;
}
int32_t ANativeWindow_lock(ANativeWindow* n, ANativeWindow_Buffer* out, ARect*) {
  if (n->dots.empty()) return -1;
  *out = {n->w, n->h, n->w, WINDOW_FORMAT_RGBX_8888, n->dots.data()};
  return 0;
}
int32_t ANativeWindow_unlockAndPost(ANativeWindow* n) {
  const char* name = std::getenv("ARK_WINDOW");
  if (!name) return 0;
  const std::string temp = std::string(name) + ".new";
  if (FILE* f = std::fopen(temp.c_str(), "wb")) {
    std::fwrite(&n->w, 4, 2, f);
    std::fwrite(n->dots.data(), 4, n->dots.size(), f);
    std::fclose(f);
    std::rename(temp.c_str(), name);
  }
  return 0;
}
void ANativeWindow_release(ANativeWindow*) {}
void ANativeWindow_acquire(ANativeWindow*) {}
ANativeWindow* ANativeWindow_fromSurface(JNIEnv*, jobject) { return &g_only; }
