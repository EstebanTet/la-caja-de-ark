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

#ifdef DSNES_SHADERS
#include <dlfcn.h>

#include <cstring>

#include "android/imagedecoder.h"
struct AImageDecoder {
  const uint8_t* file;
  size_t size;
  int w = 0, h = 0;
  bool whole = false;
};
template <class F> static F webp(const char* name) {
  static void* lib = dlopen("libwebp.so.7", RTLD_NOW);
  return reinterpret_cast<F>(lib ? dlsym(lib, name) : nullptr);
}
int AImageDecoder_createFromBuffer(const void* file, size_t size, AImageDecoder** out) {
  auto d = new AImageDecoder{(const uint8_t*)file, size};
  const auto info = webp<int (*)(const uint8_t*, size_t, int*, int*)>("WebPGetInfo");
  if (info && info(d->file, size, &d->w, &d->h)) return *out = d, 0;
  delete d;
  return -1;
}
const AImageDecoderHeaderInfo* AImageDecoder_getHeaderInfo(const AImageDecoder* d) { return d; }
int32_t AImageDecoderHeaderInfo_getWidth(const AImageDecoderHeaderInfo* d) { return d->w; }
int32_t AImageDecoderHeaderInfo_getHeight(const AImageDecoderHeaderInfo* d) { return d->h; }
int AImageDecoder_setUnpremultipliedRequired(AImageDecoder* d, bool on) { return d->whole = on, 0; }
int AImageDecoder_setAndroidBitmapFormat(AImageDecoder*, int32_t) { return 0; }
int AImageDecoder_decodeImage(AImageDecoder* d, void* to, size_t stride, size_t size) {
  const auto decode = webp<uint8_t* (*)(const uint8_t*, size_t, uint8_t*, size_t, int)>("WebPDecodeRGBAInto");
  if (!decode || !decode(d->file, d->size, (uint8_t*)to, size, (int)stride)) return -1;
  if (!d->whole) for (uint8_t* p = (uint8_t*)to; p < (uint8_t*)to + size; p += 4) for (int k = 0; k < 3; ++k) p[k] = p[k] * p[3] / 255;
  return 0;
}
void AImageDecoder_delete(AImageDecoder* d) { delete d; }
#endif
