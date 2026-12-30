#pragma once
#include <cstdint>
struct ANativeWindow;
struct ANativeWindow_Buffer {
  int32_t width, height, stride, format;
  void* bits;
};
struct ARect;
enum { WINDOW_FORMAT_RGBA_8888 = 1, WINDOW_FORMAT_RGBX_8888 = 2 };
int32_t ANativeWindow_setBuffersGeometry(ANativeWindow*, int32_t w, int32_t h, int32_t format);
int32_t ANativeWindow_lock(ANativeWindow*, ANativeWindow_Buffer* out, ARect*);
int32_t ANativeWindow_unlockAndPost(ANativeWindow*);
void ANativeWindow_release(ANativeWindow*);
void ANativeWindow_acquire(ANativeWindow*);
