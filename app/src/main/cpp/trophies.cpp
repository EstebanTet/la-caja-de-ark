#include "trophies.h"

#include <jni.h>

#include <atomic>

namespace trophies {
namespace {
std::atomic<bool> g_open{false};

// Bytes both ways: the text of the server is UTF-8, and that of JNI is not quite.
std::string bytes(JNIEnv* env, jbyteArray a) {
  std::string out(a ? (size_t)env->GetArrayLength(a) : 0, 0);
  if (!out.empty()) env->GetByteArrayRegion(a, 0, (jsize)out.size(), reinterpret_cast<jbyte*>(&out[0]));
  return out;
}
jbyteArray bytes(JNIEnv* env, const std::string& s) {
  jbyteArray out = env->NewByteArray((jsize)s.size());
  if (out) env->SetByteArrayRegion(out, 0, (jsize)s.size(), reinterpret_cast<const jbyte*>(s.data()));
  return out;
}
}  // namespace

Trophies& all() {
  static Trophies one;
  return one;
}
void frame(const uint8_t* ram, size_t size) {
  if (g_open) all().frame(ram, size);
}
void jump() {
  if (g_open) all().jump();
}
}  // namespace trophies

using namespace trophies;

extern "C" {
JNIEXPORT void JNICALL Java_com_lacajadeark_Trophies_enter(JNIEnv* env, jclass, jbyteArray user, jbyteArray secret, jboolean token) {
  all().enter(bytes(env, user), bytes(env, secret), token);
}
JNIEXPORT void JNICALL Java_com_lacajadeark_Trophies_leave(JNIEnv*, jclass) { all().leave(); }
JNIEXPORT void JNICALL Java_com_lacajadeark_Trophies_open(JNIEnv* env, jclass, jbyteArray sum) {
  all().open(bytes(env, sum));
  g_open = true;
}
JNIEXPORT void JNICALL Java_com_lacajadeark_Trophies_close(JNIEnv*, jclass) {
  g_open = false;
  all().close();
}
JNIEXPORT void JNICALL Java_com_lacajadeark_Trophies_idle(JNIEnv*, jclass) { all().idle(); }
JNIEXPORT jbyteArray JNICALL Java_com_lacajadeark_Trophies_next(JNIEnv* env, jclass, jint ms) { return bytes(env, all().next(ms)); }
JNIEXPORT void JNICALL Java_com_lacajadeark_Trophies_answer(JNIEnv* env, jclass, jint id, jint status, jbyteArray body) {
  all().answer(id, status, bytes(env, body));
}
JNIEXPORT jbyteArray JNICALL Java_com_lacajadeark_Trophies_list(JNIEnv* env, jclass) { return bytes(env, all().list()); }
}
