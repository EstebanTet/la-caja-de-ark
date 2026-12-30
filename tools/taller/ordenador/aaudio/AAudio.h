// No sound: the stream never opens, and the emulator goes by the clock.
#pragma once
#include <cstdint>
struct AAudioStream;
struct AAudioStreamBuilder;
typedef int32_t aaudio_result_t;
typedef int32_t aaudio_data_callback_result_t;
enum {
  AAUDIO_OK = 0, AAUDIO_ERROR_UNAVAILABLE = -889, AAUDIO_ERROR_TIMEOUT = -885, AAUDIO_CALLBACK_RESULT_CONTINUE = 0,
  AAUDIO_FORMAT_PCM_I16 = 1, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY = 12, AAUDIO_SHARING_MODE_SHARED = 1,
};
inline aaudio_result_t AAudio_createStreamBuilder(AAudioStreamBuilder**) { return AAUDIO_ERROR_UNAVAILABLE; }
inline const char* AAudio_convertResultToText(aaudio_result_t) { return "no sound here"; }
inline aaudio_result_t AAudioStreamBuilder_openStream(AAudioStreamBuilder*, AAudioStream**) { return AAUDIO_ERROR_UNAVAILABLE; }
template <class... T> void AAudioStreamBuilder_setChannelCount(T...) {}
template <class... T> void AAudioStreamBuilder_setDataCallback(T...) {}
template <class... T> void AAudioStreamBuilder_setErrorCallback(T...) {}
template <class... T> void AAudioStreamBuilder_setFormat(T...) {}
template <class... T> void AAudioStreamBuilder_setPerformanceMode(T...) {}
template <class... T> void AAudioStreamBuilder_setSampleRate(T...) {}
template <class... T> void AAudioStreamBuilder_setSharingMode(T...) {}
template <class... T> aaudio_result_t AAudioStreamBuilder_delete(T...) { return 0; }
template <class... T> aaudio_result_t AAudioStream_close(T...) { return 0; }
template <class... T> aaudio_result_t AAudioStream_requestStart(T...) { return 0; }
template <class... T> aaudio_result_t AAudioStream_requestStop(T...) { return 0; }
template <class... T> int32_t AAudioStream_setBufferSizeInFrames(T...) { return 0; }
template <class... T> int32_t AAudioStream_getBufferSizeInFrames(T...) { return 0; }
template <class... T> int32_t AAudioStream_getFramesPerBurst(T...) { return 192; }
template <class... T> int32_t AAudioStream_getSampleRate(T...) { return 48000; }
template <class... T> int32_t AAudioStream_getXRunCount(T...) { return 0; }
