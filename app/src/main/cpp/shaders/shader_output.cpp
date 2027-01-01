/* See shader_output.h. Everything here is private to the module. */
#define LIBRA_RUNTIME_OPENGL
#include "shader_output.h"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <android/choreographer.h>
#include <android/log.h>
#include <android/looper.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "../light/light_gl.h"
#include "../light/pace.h"
#include "../light/tape.h"
#include "third_party/librashader_ld.h"

#define LOG_TAG "DsnesShader"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace dsnes_shader {
namespace {

/* ---- librashader, loaded once ---- */

libra_instance_t g_lib;
bool g_libOk = false;
std::once_flag g_libOnce;

void loadLibrary() {
  g_lib = librashader_load_instance();
  g_libOk = g_lib.instance_loaded;
  LOGI("librashader %s", g_libOk ? "loaded" : "not found: shaders are unavailable");
}

/// Logs and frees a librashader error. True if there was one.
bool failed(const char* what, libra_error_t error) {
  if (!error) return false;
  char* message = nullptr;
  g_lib.error_write(error, &message);
  LOGE("%s: %s", what, message ? message : "unknown error");
  if (message) g_lib.error_free_string(&message);
  g_lib.error_free(&error);
  return true;
}

const void* glLoader(const char* name) {
  return reinterpret_cast<const void*>(eglGetProcAddress(name));
}

/* ---- the preset, shared by both outputs ---- */

std::mutex g_presetMutex;
std::string g_preset;
unsigned g_presetGen = 0;
std::atomic<bool> g_tooMuch{false};
std::atomic<bool> g_plain{false};  // the app's own drawing was asked for and is not done: the letters must come in the picture

double nowMs() {
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
std::atomic<bool> g_smooth{true};
std::atomic<float> g_tape{-1};  // running back: what is empty at each side of the picture, of its width; -1: it does not
std::mutex g_sheetsMutex;
ark_light::Light::Sheets g_sheets, g_guises;
ark_light::Light::Arts g_arts;

/* ---- EGL ---- */

struct Egl {
  EGLDisplay display = EGL_NO_DISPLAY;
  EGLContext context = EGL_NO_CONTEXT;
  EGLSurface surface = EGL_NO_SURFACE;
  /* GLSL ES version that matches the context: presets that use arrays of arrays need 310. */
  uint16_t glslVersion = 300;

  bool init(ANativeWindow* window) {
    display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr)) return false;
    const EGLint configAttrs[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE,
                                  EGL_WINDOW_BIT,      EGL_RED_SIZE,       8,
                                  EGL_GREEN_SIZE,      8,                  EGL_BLUE_SIZE,
                                  8,                   EGL_ALPHA_SIZE,     8,
                                  EGL_NONE};
    EGLConfig config;
    EGLint count = 0;
    if (!eglChooseConfig(display, configAttrs, &config, 1, &count) || count < 1) return false;
    const EGLint contextAttrs32[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 2,
                                     EGL_NONE};
    context = eglCreateContext(display, config, EGL_NO_CONTEXT, contextAttrs32);
    if (context != EGL_NO_CONTEXT) {
      glslVersion = 320;
    } else {
      const EGLint contextAttrs30[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
      context = eglCreateContext(display, config, EGL_NO_CONTEXT, contextAttrs30);
    }
    if (context == EGL_NO_CONTEXT) return false;
    surface = eglCreateWindowSurface(display, config, window, nullptr);
    if (surface == EGL_NO_SURFACE) return false;
    return eglMakeCurrent(display, surface, surface, context) == EGL_TRUE;
  }

  void destroy() {
    if (display == EGL_NO_DISPLAY) return;
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (surface != EGL_NO_SURFACE) eglDestroySurface(display, surface);
    if (context != EGL_NO_CONTEXT) eglDestroyContext(display, context);
    eglTerminate(display);
    display = EGL_NO_DISPLAY;
    context = EGL_NO_CONTEXT;
    surface = EGL_NO_SURFACE;
  }
};

/* ---- the beats of the screen, for the thread that draws ---- */

class Screen {
 public:
  /// The next one, in milliseconds of nowMs(); -1 if there is none in a while (the screen is off).
  double beat() {
    if (!choreographer_) {
      ALooper_prepare(0);
      choreographer_ = AChoreographer_getInstance();
      if (!choreographer_) return -1;
    }
    if (!asked_) {
      asked_ = true;
      AChoreographer_postFrameCallback64(choreographer_, [](int64_t at, void* me) {
        static_cast<Screen*>(me)->at_ = at / 1e6;
        static_cast<Screen*>(me)->asked_ = false;
      }, this);
    }
    const double until = nowMs() + 50;
    while (asked_) {
      const double left = until - nowMs();
      if (left <= 0) return -1;
      ALooper_pollOnce((int)left + 1, nullptr, nullptr, nullptr);
    }
    return at_;
  }

 private:
  AChoreographer* choreographer_ = nullptr;
  double at_ = 0;
  bool asked_ = false;
};

/* ---- a hardware buffer seen as a GL texture (render thread only) ---- */

class BufferTextures {
 public:
  ~BufferTextures() { clear(); }

  /// Framebuffer to read the buffer from, or 0 when the driver cannot import it.
  GLuint framebufferFor(EGLDisplay display, AHardwareBuffer* buffer) {
    auto found = entries_.find(buffer);
    if (found != entries_.end()) return found->second.fbo;
    if (entries_.size() >= kMaxEntries) clear();
    if (!load(display)) return 0;
    Entry entry;
    EGLClientBuffer client = getClientBuffer_(buffer);
    const EGLint attrs[] = {EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE};
    entry.image = createImage_(display, EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID, client, attrs);
    if (entry.image == EGL_NO_IMAGE_KHR) return 0;
    entry.display = display;
    glGenTextures(1, &entry.tex);
    glBindTexture(GL_TEXTURE_2D, entry.tex);
    imageTarget_(GL_TEXTURE_2D, entry.image);
    glGenFramebuffers(1, &entry.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, entry.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, entry.tex, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
      LOGE("hardware buffer is not readable as a framebuffer");
      destroy(entry);
      return 0;
    }
    AHardwareBuffer_acquire(buffer);  // keeps the pointer unique while it is a cache key
    entries_[buffer] = entry;
    return entry.fbo;
  }

  void clear() {
    for (auto& item : entries_) {
      destroy(item.second);
      AHardwareBuffer_release(item.first);
    }
    entries_.clear();
  }

 private:
  struct Entry {
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLImageKHR image = EGL_NO_IMAGE_KHR;
    GLuint tex = 0, fbo = 0;
  };
  static constexpr size_t kMaxEntries = 8;

  bool load(EGLDisplay) {
    if (loaded_) return getClientBuffer_ && createImage_ && imageTarget_;
    loaded_ = true;
    getClientBuffer_ = reinterpret_cast<PFNEGLGETNATIVECLIENTBUFFERANDROIDPROC>(
        eglGetProcAddress("eglGetNativeClientBufferANDROID"));
    createImage_ = reinterpret_cast<PFNEGLCREATEIMAGEKHRPROC>(eglGetProcAddress("eglCreateImageKHR"));
    destroyImage_ =
        reinterpret_cast<PFNEGLDESTROYIMAGEKHRPROC>(eglGetProcAddress("eglDestroyImageKHR"));
    imageTarget_ = reinterpret_cast<PFNGLEGLIMAGETARGETTEXTURE2DOESPROC>(
        eglGetProcAddress("glEGLImageTargetTexture2DOES"));
    return getClientBuffer_ && createImage_ && imageTarget_;
  }

  void destroy(Entry& entry) {
    if (entry.fbo) glDeleteFramebuffers(1, &entry.fbo);
    if (entry.tex) glDeleteTextures(1, &entry.tex);
    if (entry.image != EGL_NO_IMAGE_KHR && destroyImage_) destroyImage_(entry.display, entry.image);
    entry = Entry();
  }

  std::map<AHardwareBuffer*, Entry> entries_;
  bool loaded_ = false;
  PFNEGLGETNATIVECLIENTBUFFERANDROIDPROC getClientBuffer_ = nullptr;
  PFNEGLCREATEIMAGEKHRPROC createImage_ = nullptr;
  PFNEGLDESTROYIMAGEKHRPROC destroyImage_ = nullptr;
  PFNGLEGLIMAGETARGETTEXTURE2DOESPROC imageTarget_ = nullptr;
};

/* ---- the drawing itself (render thread only) ---- */

class Renderer {
 public:
  ~Renderer() { release(); }

  /// GLSL ES version of the context the chains are built in; set before the first preset.
  void setGlslVersion(uint16_t version) { glslVersion_ = version; }

  /// Builds the filter chain for `preset` ("" = none, the picture is just scaled).
  void setPreset(const std::string& preset) {
    freeChain();
    own_ = !preset.empty() && preset[0] == '@';
    lit_ = preset == "@light";
    going_ = false;
    calm_ = false;
    g_tooMuch = false;
    g_plain = false;
    if (own_) {
      light_.sheets([](int n) {
        std::lock_guard<std::mutex> lock(g_sheetsMutex);
        return g_sheets ? g_sheets(n) : nullptr;
      });
      light_.arts([](int n) {
        std::lock_guard<std::mutex> lock(g_sheetsMutex);
        return g_arts ? g_arts(n) : nullptr;
      });
      light_.guises([](int n) {
        std::lock_guard<std::mutex> lock(g_sheetsMutex);
        return g_guises ? g_guises(n) : nullptr;
      });
      if (light_.ready()) return;
      LOGE("this GPU cannot draw the big picture");
      own_ = false;
      g_plain = true;
      g_tooMuch = true;
    }
    if (preset.empty() || preset[0] == '@') return;
    chain_ = createChain(preset);
    frameCount_ = 0;
    checked_ = false;
    if (chain_) LOGI("preset ready: %s", preset.c_str());
  }

  void drawPixels(EGLDisplay display, EGLSurface surface, const uint32_t* pixels, unsigned width,
                  unsigned height, const ark_light::Moment& moment) {
    if (!prepare(display, surface, width, height)) return;
    if (own_) {
      drawOwn(display, surface, pixels, width, height, moment);
      return;
    }
    glBindTexture(GL_TEXTURE_2D, srcTex_);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, (GLsizei)width, (GLsizei)height, GL_RGBA,
                    GL_UNSIGNED_BYTE, pixels);
    present(display, surface, width, height);
  }

  void drawBuffer(EGLDisplay display, EGLSurface surface, AHardwareBuffer* buffer) {
    AHardwareBuffer_Desc desc;
    AHardwareBuffer_describe(buffer, &desc);
    if (!prepare(display, surface, desc.width, desc.height)) return;
    const GLuint from = buffers_.framebufferFor(display, buffer);
    if (!from) {
      LOGE("cannot read the bottom frame (%ux%u)", desc.width, desc.height);
      return;
    }
    /* Copying into our own texture keeps librashader off the imported one: its mip
       filter and edge rules need a texture we set up ourselves. */
    glBindFramebuffer(GL_READ_FRAMEBUFFER, from);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, srcFbo_);
    glBlitFramebuffer(0, 0, (GLint)desc.width, (GLint)desc.height, 0, 0, (GLint)desc.width,
                      (GLint)desc.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    present(display, surface, desc.width, desc.height);
  }

  /* Draws again the last picture copied by `drawBuffer()` (a new preset, a new window size),
     without reading the hardware buffer: the engine may be drawing on it by now. */
  void redrawSource(EGLDisplay display, EGLSurface surface) {
    if (!srcW_ || !srcH_ || !prepare(display, surface, srcW_, srcH_)) return;
    present(display, surface, srcW_, srcH_);
  }

  /// Frees what needs the GL context; call with it current.
  void release() {
    freeChain();
    light_.release();
    tape_.release();
    buffers_.clear();
    GLuint fbos[2] = {srcFbo_, outFbo_};
    GLuint textures[2] = {srcTex_, outTex_};
    if (srcTex_) glDeleteTextures(2, textures);
    if (srcFbo_) glDeleteFramebuffers(2, fbos);
    srcTex_ = outTex_ = srcFbo_ = outFbo_ = 0;
    srcW_ = srcH_ = outW_ = outH_ = 0;
  }

  /* The app draws by itself, and between two pictures too: then they go by the beats of the screen. */
  bool paced() const { return own_ && g_smooth && !calm_; }

  /* The next picture, that begins at [start] and lasts [every]. Nothing is drawn yet. */
  void take(EGLDisplay display, EGLSurface surface, const uint32_t* pixels, unsigned width, unsigned height, const ark_light::Moment& moment, double start, double every) {
    if (!prepare(display, surface, width, height)) return;
    light_.take(pixels, width, height, moment, lit_);
    due_ = start, every_ = every;
  }

  /* What is to be seen at [at], on the screen at [shown]. */
  void beat(EGLDisplay display, EGLSurface surface, double at, double shown) {
    if (!srcW_ || !prepare(display, surface, srcW_, srcH_)) return;
    const float p = light_.moves() && every_ > 12 ? (float)std::min(std::max((at - due_) / every_, 0.), 1.) : 1.f;
    going_ = p < 1;
    paint(p);
    static const auto stamp = reinterpret_cast<PFNEGLPRESENTATIONTIMEANDROIDPROC>(eglGetProcAddress("eglPresentationTimeANDROID"));
    if (stamp) stamp(display, surface, (EGLnsecsANDROID)(shown * 1e6));
    show(display, surface, outFbo_, outW_, outH_, GL_NEAREST);
  }

  /* There are moments still to draw before the last picture. */
  bool going() const { return own_ && going_; }

  void go(EGLDisplay display, EGLSurface surface) {
    if (!srcW_ || !prepare(display, surface, srcW_, srcH_)) return;
    paint(part());
    show(display, surface, outFbo_, outW_, outH_, GL_NEAREST);  // waits for the screen
  }

  /* Pictures are being lost, and the game must go smoothly before anything else: one thing less to draw. */
  void ease(int lost) {
    if (!own_) return;
    if (lost == ark_light::Pace::kBack) {
      LOGE("no more pictures lost: smooth again");
      calm_ = false;
      return;
    }
    LOGE("%d%% of the pictures lost: simpler from now on", lost);
    if (g_smooth && !calm_) {
      calm_ = true;
      return;
    }
    g_tooMuch = true;
    if (lit_) lit_ = false;
    else if (lost >= 50) own_ = false, g_plain = true;  // the plain picture is ugly: only where there is no other way
  }

 private:
  void drawOwn(EGLDisplay display, EGLSurface surface, const uint32_t* pixels, unsigned width,
               unsigned height, const ark_light::Moment& moment) {
    const double now = nowMs();
    // When this picture should have come, not when it did: the console does not give them all at the same distance.
    const double gap = now - came_;
    came_ = now;
    if (gap < 100) every_ += (gap - every_) * .05;
    due_ += every_;
    due_ = std::abs(now - due_) > 40 ? now : due_ + (now - due_) * .1;
    light_.take(pixels, width, height, moment, lit_);
    paint(part());
    show(display, surface, outFbo_, outW_, outH_, GL_NEAREST);
  }

  // How much of the way from the picture before to the last one is to be seen now.
  float part() {
    const float p = g_smooth && !calm_ && light_.moves() && every_ > 12 ? (float)std::min(std::max((nowMs() - due_) / every_, 0.), 1.) : 1.f;
    going_ = p < 1;
    return p;
  }

  void paint(float part) { light_.draw(part, g_smooth && !calm_, lit_, nowMs() / 1000, outFbo_, outW_, outH_); }

  bool prepare(EGLDisplay display, EGLSurface surface, unsigned width, unsigned height) {
    EGLint surfaceW = 0, surfaceH = 0;
    eglQuerySurface(display, surface, EGL_WIDTH, &surfaceW);
    eglQuerySurface(display, surface, EGL_HEIGHT, &surfaceH);
    if (surfaceW <= 0 || surfaceH <= 0 || width == 0 || height == 0) return false;
    ensureTextures(width, height, (unsigned)surfaceW, (unsigned)surfaceH);
    return true;
  }

  /// The source texture holds the picture: run the chain and put the result on the window.
  void present(EGLDisplay display, EGLSurface surface, unsigned width, unsigned height) {
    EGLint surfaceW = 0, surfaceH = 0;
    eglQuerySurface(display, surface, EGL_WIDTH, &surfaceW);
    eglQuerySurface(display, surface, EGL_HEIGHT, &surfaceH);
    GLuint readFbo = srcFbo_;
    unsigned readW = width, readH = height;
    GLenum filter = GL_LINEAR;  // plain scaling, when there is no shader
    if (chain_) {
      libra_image_gl_t in = {srcTex_, GL_RGBA8, width, height};
      libra_image_gl_t out = {outTex_, GL_RGBA8, (uint32_t)surfaceW, (uint32_t)surfaceH};
      libra_viewport_t viewport = {0, 0, (uint32_t)surfaceW, (uint32_t)surfaceH};
      frame_gl_opt_t options = {};
      options.version = LIBRASHADER_CURRENT_VERSION;
      options.frame_direction = 1;
      options.total_subframes = 1;
      options.current_subframe = 1;
      options.frames_per_second = 60.0f;
      options.frametime_delta = 16;
      /* The last pass draws a quad over [0,1]: RetroArch's ortho(0,1,0,1,-1,1). */
      const float mvp[16] = {2, 0, 0, 0, 0, 2, 0, 0, 0, 0, -1, 0, -1, -1, 0, 1};
      if (failed("filter_chain_frame",
                 g_lib.gl_filter_chain_frame(&chain_, frameCount_++, in, out, &viewport, mvp,
                                             &options))) {
        freeChain();  // keep showing the picture, without the shader
      } else if (blackOutput(width, height, (unsigned)surfaceW, (unsigned)surfaceH)) {
        LOGE("the shader draws nothing on this GPU: showing the plain picture");
        freeChain();
      } else {
        readFbo = outFbo_;
        readW = (unsigned)surfaceW;
        readH = (unsigned)surfaceH;
        filter = GL_NEAREST;
      }
    }

    show(display, surface, readFbo, readW, readH, filter);
  }

  /* Rows are stored top first, in the source and in the shader's output, so the blit
     flips them for the window (origin at the bottom left). */
  void show(EGLDisplay display, EGLSurface surface, GLuint readFbo, unsigned readW, unsigned readH,
            GLenum filter) {
    EGLint surfaceW = 0, surfaceH = 0;
    eglQuerySurface(display, surface, EGL_WIDTH, &surfaceW);
    eglQuerySurface(display, surface, EGL_HEIGHT, &surfaceH);
    const float tape = g_tape;
    if (tape < 0 || !tape_.draw(readFbo, (int)readW, (int)readH, filter, surfaceW, surfaceH, (float)std::fmod(nowMs() / 1000, 600.), tape)) {
      glBindFramebuffer(GL_READ_FRAMEBUFFER, readFbo);
      glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
      glBlitFramebuffer(0, 0, (GLint)readW, (GLint)readH, 0, surfaceH, surfaceW, 0,
                        GL_COLOR_BUFFER_BIT, filter);
    }
    // The alpha of a picture may hold its layers: the window is always solid.
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    eglSwapBuffers(display, surface);
  }

  /* Some GPUs (OpenGL ES 3.0 ones) accept a preset and then draw only black, without any
     error. Looked at once per preset, on the first picture that is not black itself. */
  bool blackOutput(unsigned w, unsigned h, unsigned outW, unsigned outH) {
    if (checked_ || !anyLight(srcFbo_, w, h)) return false;
    checked_ = true;
    return !anyLight(outFbo_, outW, outH);
  }

  bool anyLight(GLuint fbo, unsigned w, unsigned h) {
    std::vector<uint32_t> px((size_t)w * h);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, (GLsizei)w, (GLsizei)h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    if (glGetError() != GL_NO_ERROR) return true;  // cannot tell: leave the shader on
    return std::any_of(px.begin(), px.end(), [](uint32_t c) { return (c & 0xf0f0f0) != 0; });
  }

  libra_gl_filter_chain_t createChain(const std::string& preset) {
    libra_shader_preset_t handle = nullptr;
    if (failed("preset_create", g_lib.preset_create(preset.c_str(), &handle))) return nullptr;
    filter_chain_gl_opt_t options = {};
    options.version = LIBRASHADER_CURRENT_VERSION;
    options.glsl_version = glslVersion_;
    options.disable_cache = true;  // the shader cache needs desktop GL (DSA)
    libra_gl_filter_chain_t chain = nullptr;
    if (failed("filter_chain_create",
               g_lib.gl_filter_chain_create(&handle, glLoader, &options, &chain))) {
      return nullptr;
    }
    return chain;
  }

  void freeChain() {
    if (!chain_) return;
    failed("filter_chain_free", g_lib.gl_filter_chain_free(&chain_));
    chain_ = nullptr;
  }

  void makeTexture(GLuint& tex, GLuint& fbo, unsigned w, unsigned h, GLint minMag,
                   bool sourceTexture) {
    if (!tex) glGenTextures(1, &tex);
    if (!fbo) glGenFramebuffers(1, &fbo);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minMag);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, minMag);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    /* librashader's samplers always use a mipmap filter: a texture with a single level is
       incomplete (it samples black) unless its last level is 0. */
    if (sourceTexture) glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
  }

  void ensureTextures(unsigned w, unsigned h, unsigned outW, unsigned outH) {
    if (w != srcW_ || h != srcH_) {
      makeTexture(srcTex_, srcFbo_, w, h, GL_NEAREST, true);
      srcW_ = w;
      srcH_ = h;
    }
    if (outW != outW_ || outH != outH_) {
      makeTexture(outTex_, outFbo_, outW, outH, GL_LINEAR, false);
      outW_ = outW;
      outH_ = outH;
    }
  }

  libra_gl_filter_chain_t chain_ = nullptr;
  size_t frameCount_ = 0;
  bool checked_ = false;  // blackOutput() has seen this chain's picture
  uint16_t glslVersion_ = 300;
  GLuint srcTex_ = 0, outTex_ = 0, srcFbo_ = 0, outFbo_ = 0;
  unsigned srcW_ = 0, srcH_ = 0, outW_ = 0, outH_ = 0;
  BufferTextures buffers_;
  ark_light::Light light_;
  ark_light::Tape tape_;
  double came_ = 0, due_ = 0, every_ = 20;  // ms
  bool going_ = false;
  bool own_ = false, lit_ = false;  // the app's own drawing, and with light
  bool calm_ = false;  // no moments between two pictures
};

/* ---- one screen: a window, a render thread and the latest picture waiting for it ---- */

class Output {
 public:
  /* Starts drawing on `window` (the output takes its own reference). False if EGL fails. */
  bool start(ANativeWindow* window) {
    stop();
    {
      std::lock_guard<std::mutex> lock(mutex_);
      stop_ = false;
      fresh_ = false;
      paced_ = false;
      shots_.clear();
      pixels_.clear();
      clearBuffer();
      forceChain_ = true;  // the new thread builds the chain for the current preset
    }
    ANativeWindow_acquire(window);
    auto ready = std::make_shared<std::promise<bool>>();
    std::future<bool> result = ready->get_future();
    thread_ = std::thread([this, window, ready] { run(window, ready); });
    if (!result.get()) {
      thread_.join();
      return false;
    }
    owns_ = true;
    return true;
  }

  void stop() {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      stop_ = true;
    }
    cv_.notify_all();
    if (thread_.joinable()) thread_.join();
    owns_ = false;
    std::lock_guard<std::mutex> lock(mutex_);
    clearBuffer();
  }

  int lost() const { return lost_; }
  bool owns() const { return owns_.load(); }

  /* The lock keeps the notification from slipping between the render thread's check of its
     wait condition and its going to sleep. */
  void wake() {
    { std::lock_guard<std::mutex> lock(mutex_); }
    cv_.notify_all();
  }

  void submitPixels(const uint32_t* rgba, unsigned width, unsigned height, size_t stride, const ark_light::Moment& moment) {
    if (!owns_.load() || !rgba || !width || !height) return;
    if (paced_) {
      {
        std::lock_guard<std::mutex> lock(mutex_);
        Shot s;
        if (!spare_.empty()) s = std::move(spare_.back()), spare_.pop_back();
        s.pixels.resize((size_t)width * height);
        for (unsigned y = 0; y < height; ++y) std::copy(rgba + y * stride, rgba + y * stride + width, s.pixels.begin() + (size_t)y * width);
        s.w = width, s.h = height;
        s.moment = moment;
        const double now = nowMs();
        s.start = clock_.given(now), s.every = clock_.every();
        const bool lost = shots_.size() >= kShots;
        if (lost) {  // the one before was not drawn
          s.moment.cut |= shots_.back().moment.cut;
          spare_.push_back(std::move(shots_.back()));
          shots_.pop_back();
        }
        shots_.push_back(std::move(s));
        if (const int much = pace_.given(now, lost)) ease_ = much;
        lost_ = pace_.share();
        clearBuffer();
      }
      cv_.notify_one();
      return;
    }
    {
      std::lock_guard<std::mutex> lock(mutex_);
      pixels_.resize((size_t)width * height);
      for (unsigned y = 0; y < height; ++y) {
        std::copy(rgba + y * stride, rgba + y * stride + width,
                  pixels_.begin() + (size_t)y * width);
      }
      pixelsW_ = width;
      pixelsH_ = height;
      if (const int lost = pace_.given(nowMs(), fresh_)) ease_ = lost;
      lost_ = pace_.share();
      const bool cut = moment.cut || (fresh_ && moment_.cut);  // that one was not drawn
      moment_ = moment;
      moment_.cut = cut;
      clearBuffer();
      fresh_ = true;
    }
    cv_.notify_one();
  }

  void submitBuffer(AHardwareBuffer* buffer) {
    if (!owns_.load() || !buffer) return;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      AHardwareBuffer_acquire(buffer);
      clearBuffer();
      buffer_ = buffer;
      fresh_ = true;
    }
    cv_.notify_one();
  }

 private:
  /* A picture, and when it begins to be seen. */
  struct Shot {
    std::vector<uint32_t> pixels;
    unsigned w = 0, h = 0;
    ark_light::Moment moment;
    double start = 0, every = 20;
  };
  static constexpr size_t kShots = 3;

  /* Called with mutex_ held. */
  void clearBuffer() {
    if (buffer_) AHardwareBuffer_release(buffer_);
    buffer_ = nullptr;
  }

  void run(ANativeWindow* window, std::shared_ptr<std::promise<bool>> ready) {
    Egl egl;
    if (!egl.init(window)) {
      LOGE("EGL setup failed (0x%x)", eglGetError());
      egl.destroy();
      ANativeWindow_release(window);
      ready->set_value(false);
      return;
    }
    ready->set_value(true);

    Renderer renderer;
    renderer.setGlslVersion(egl.glslVersion);
    std::vector<uint32_t> picture;  // the last top-screen picture, kept for redraws
    unsigned pictureW = 0, pictureH = 0;
    ark_light::Moment pictureMoment;
    AHardwareBuffer* frame = nullptr;  // a bottom-screen frame not drawn yet
    bool lastWasBuffer = false;
    unsigned seenGen = ~0u;
    Screen screen;
    ark_light::Beats beats;
    std::vector<Shot> due;

    for (;;) {
      paced_ = renderer.paced();
      double at = -1;
      if (paced_) {
        {  // nothing to do until there is a picture
          std::unique_lock<std::mutex> lock(mutex_);
          if (!renderer.going()) cv_.wait(lock, [&] { return stop_ || !shots_.empty() || fresh_ || ease_ || forceChain_ || presetGenChanged(seenGen); });
        }
        at = screen.beat();
        if (at >= 0 && !beats.draw(at)) continue;
        if (at < 0) at = nowMs();
      }
      std::string preset;
      bool presetChanged = false, haveNew = false;
      int ease = 0;
      {
        std::unique_lock<std::mutex> lock(mutex_);
        if (paced_) {
          while (!shots_.empty() && shots_.front().start <= at) due.push_back(std::move(shots_.front())), shots_.pop_front();
        } else if (!shots_.empty()) {  // it was, until now: only the last one counts
          if (!fresh_) {
            Shot& s = shots_.back();
            pixels_.swap(s.pixels);
            pixelsW_ = s.w, pixelsH_ = s.h;
            moment_ = s.moment;
            for (const Shot& one : shots_) moment_.cut |= one.moment.cut;
            fresh_ = true;
          }
          shots_.clear();
        }
        if (!paced_ && !renderer.going()) cv_.wait(lock, [&] { return stop_ || fresh_ || presetGenChanged(seenGen); });
        if (stop_) break;
        if (presetGenChanged(seenGen) || forceChain_) {
          std::lock_guard<std::mutex> presetLock(g_presetMutex);
          seenGen = g_presetGen;
          preset = g_preset;
          presetChanged = true;
          forceChain_ = false;
          pace_ = {};
        }
        std::swap(ease, ease_);
        if (fresh_) {
          if (buffer_) {
            if (frame) AHardwareBuffer_release(frame);
            frame = buffer_;
            buffer_ = nullptr;
            lastWasBuffer = true;
            picture.clear();
          } else {
            picture.swap(pixels_);
            pictureW = pixelsW_;
            pictureH = pixelsH_;
            pictureMoment = moment_;
            if (frame) AHardwareBuffer_release(frame);
            frame = nullptr;
            lastWasBuffer = false;
          }
          fresh_ = false;
          haveNew = true;
        }
      }
      /* Compiling the shaders takes a few hundred ms; the caller does not wait for it, it
         only keeps handing over (and replacing) the latest picture. */
      if (presetChanged) renderer.setPreset(preset);
      else if (ease) renderer.ease(ease);
      if (paced_ && !presetChanged && !haveNew) {
        for (Shot& s : due) {
          renderer.take(egl.display, egl.surface, s.pixels.data(), s.w, s.h, s.moment, s.start, s.every);
          picture.swap(s.pixels);
          pictureW = s.w, pictureH = s.h;
          pictureMoment = std::move(s.moment);
          pictureMoment.cut = false;
          lastWasBuffer = false;
        }
        if (!due.empty() || renderer.going()) renderer.beat(egl.display, egl.surface, at, at + (beats.each() + .5) * beats.period());
        std::lock_guard<std::mutex> lock(mutex_);
        for (Shot& s : due) if (spare_.size() < kShots) spare_.push_back(std::move(s));
        due.clear();
        continue;
      }
      due.clear();
      if (!(haveNew || presetChanged)) {
        if (renderer.going()) renderer.go(egl.display, egl.surface);
        continue;
      }
      if (frame) {
        renderer.drawBuffer(egl.display, egl.surface, frame);
        AHardwareBuffer_release(frame);  // the texture holds a copy: later redraws use that
        frame = nullptr;
      } else if (lastWasBuffer) {
        renderer.redrawSource(egl.display, egl.surface);
      } else if (pictureW && pictureH && !picture.empty()) {
        renderer.drawPixels(egl.display, egl.surface, picture.data(), pictureW, pictureH, pictureMoment);
        pictureMoment.cut = false;
      }
    }

    if (frame) AHardwareBuffer_release(frame);
    renderer.release();
    egl.destroy();
    ANativeWindow_release(window);
  }

  static bool presetGenChanged(unsigned seen) {
    std::lock_guard<std::mutex> lock(g_presetMutex);
    return g_presetGen != seen;
  }

  std::mutex mutex_;
  std::condition_variable cv_;
  std::vector<uint32_t> pixels_;  // latest picture, waiting for the render thread
  unsigned pixelsW_ = 0, pixelsH_ = 0;
  ark_light::Moment moment_;
  AHardwareBuffer* buffer_ = nullptr;  // latest bottom frame, waiting for the render thread
  bool fresh_ = false;
  bool stop_ = false;
  std::atomic<bool> paced_{false};  // by the beats of the screen: the pictures wait in a row
  std::deque<Shot> shots_;
  std::vector<Shot> spare_;
  ark_light::Clock clock_;
  ark_light::Pace pace_;
  std::atomic<int> lost_{-1};
  int ease_ = 0;  // for the render thread: it does not keep up
  bool forceChain_ = false;
  std::thread thread_;
  std::atomic<bool> owns_{false};
};

Output g_top;
Output g_bottom;

ark_light::Moment g_moment;  // of the next picture, on the thread that gives them

/* Starts `output` on `window` when a preset is set and librashader is there, if it needs it. */
bool startOutput(Output& output, ANativeWindow* window) {
  output.stop();
  bool own;
  {
    std::lock_guard<std::mutex> lock(g_presetMutex);
    own = !g_preset.empty() && g_preset[0] == '@';
  }
  if (!window || !presetSet() || (!own && !available())) return false;
  return output.start(window);
}

}  // namespace

bool available() {
  std::call_once(g_libOnce, loadLibrary);
  return g_libOk;
}

void setPreset(const std::string& path) {
  {
    std::lock_guard<std::mutex> lock(g_presetMutex);
    if (g_preset == path) return;
    g_preset = path;
    ++g_presetGen;
    g_tooMuch = false;
  }
  g_top.wake();
  g_bottom.wake();
}

bool presetSet() {
  std::lock_guard<std::mutex> lock(g_presetMutex);
  return !g_preset.empty();
}

bool setWindow(ANativeWindow* window) { return startOutput(g_top, window); }

bool ownsWindow() { return g_top.owns(); }

void submit(const uint32_t* rgba, unsigned width, unsigned height, size_t stridePixels) {
  g_top.submitPixels(rgba, width, height, stridePixels, g_moment);
}

void tell(const ark_light::Moment& moment) { g_moment = moment; }

bool wantsTags() {
  std::lock_guard<std::mutex> lock(g_presetMutex);
  return !g_plain && !g_preset.empty() && g_preset[0] == '@';
}

void setSmooth(bool on) { g_smooth = on; }
void setTape(float side) { g_tape = side; }

void setSheets(ark_light::Light::Sheets from) {
  std::lock_guard<std::mutex> lock(g_sheetsMutex);
  g_sheets = std::move(from);
}

void setGuises(ark_light::Light::Sheets from) {
  std::lock_guard<std::mutex> lock(g_sheetsMutex);
  g_guises = std::move(from);
}

void setArts(ark_light::Light::Arts from) {
  std::lock_guard<std::mutex> lock(g_sheetsMutex);
  g_arts = std::move(from);
}

bool tooMuch() { return g_tooMuch; }

int lost() { return g_top.lost(); }

bool setBottomWindow(ANativeWindow* window) { return startOutput(g_bottom, window); }

void submitBottom(AHardwareBuffer* buffer) { g_bottom.submitBuffer(buffer); }

}  // namespace dsnes_shader
