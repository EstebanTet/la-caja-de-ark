/* Shader output for the built-in emulator's two screens.

   A self-contained module. Each screen is an "output": it owns an EGL/GLES context on a
   window, runs a RetroArch Slang preset on every picture through librashader, and shows the
   result. The module knows nothing about the emulator or about Flutter. The top screen
   receives RGBA pixels that are already cropped; the bottom screen receives the frames the
   bottom Flutter engine renders (Android hardware buffers).

   librashader is loaded at run time (dlopen "librashader.so"), so the app works without it:
   `available()` is then false and no output ever takes a window.

   Threads: every function is safe to call from any thread. Drawing happens on each output's
   own render thread, so submitting a picture never waits for the GPU. */
#pragma once

#include <android/hardware_buffer.h>
#include <android/native_window.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "../light/moment.h"

namespace dsnes_shader {

/// True if librashader could be loaded. The presets that begin with "@" do not need it.
bool available();

/* Preset to use (a .slangp path); "" turns shaders off. It applies to the next
   `setWindow()` / `setBottomWindow()`: switching between "off" and "on" needs a new window,
   because a window cannot be drawn on by the CPU and by EGL in the same session. */
void setPreset(const std::string& path);

/* Preset in use. When an output owns a window and this changes, its render thread rebuilds
   the filter chain by itself (the picture keeps showing). */
bool presetSet();

/* Top screen. Gives the module the window to draw on (nullptr releases it). With a preset
   set and librashader available, the module takes the window over and returns true; the
   caller must then stop drawing on it. Otherwise it returns false and the caller keeps its
   own drawing. */
bool setWindow(ANativeWindow* window);

/// True while the module draws on the top window.
bool ownsWindow();

/* What goes with the next picture given to `submit()`. Only the app's own drawing (the presets
   "@big" and "@light", light/light_gl.h) looks at it, and at the tags in the alpha. */
void tell(const ark_light::Moment& moment);

/* The preset in use looks at the tags of the picture (wide/wide.h): they go in the alpha. */
bool wantsTags();

/* With the app's own drawing: also the moments between two pictures of the console, as many as the
   screen can show. What is seen is then up to one picture late. */
void setSmooth(bool on);

/* The picture as a video tape that runs back (light/tape.h), whatever the preset. [side]: what is empty at each side of it,
   of its width; -1: as it is. */
void setTape(float side);

/* True once this GPU has turned out to be too slow or too old for the preset in use, which is
   then drawn more simply. */
bool tooMuch();
/// Whoever has the sheets of the places painted again (light/redrawn.h). Before the first picture; it is asked from the render thread.
void setSheets(std::function<std::shared_ptr<const std::vector<uint32_t>>(int)> from);
/// The same, with those of Ark (light/guise.h).
void setGuises(std::function<std::shared_ptr<const std::vector<uint32_t>>(int)> from);
/// And those of the introduction.
void setArts(std::function<std::shared_ptr<const ark_light::Over>(int)> from);
/// Of the last pictures for the top screen, how many in a hundred were never drawn; -1: not known.
int lost();

/* Hands over the next top-screen picture: `rgba` is `width` x `height` pixels in memory
   order R,G,B,A, `stridePixels` pixels per row. The pixels are copied. Only the latest
   picture is kept if the render thread is busy. */
void submit(const uint32_t* rgba, unsigned width, unsigned height, size_t stridePixels);

/* Bottom screen. Same contract as `setWindow()`, for the window the shaded bottom screen is
   shown on. */
bool setBottomWindow(ANativeWindow* window);

/* Hands over the next frame of the bottom screen, an RGBA8 hardware buffer the module can
   sample. The module keeps its own reference to the buffer; the caller may release its own
   right away. Only the latest frame is kept. */
void submitBottom(AHardwareBuffer* buffer);

}  // namespace dsnes_shader
