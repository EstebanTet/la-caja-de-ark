// An emulator that plays nothing, to try GameActivity on a computer (GameActivityTest.kt):
//   g++ -shared -fPIC -I$JAVA_HOME/include -I$JAVA_HOME/include/linux app/src/test/cpp/fake.cpp -o <ARK_FAKE>/libark.so
// What is asked of it is written, one line each, in the file of ARK_FAKE_LOG.
#include <jni.h>

#include <cstdio>
#include <cstdlib>
#include <string>

static int g_state = 0;

static void note(const std::string& what) {
  FILE* f = std::fopen(std::getenv("ARK_FAKE_LOG"), "a");
  std::fprintf(f, "%s\n", what.c_str());
  std::fclose(f);
}
static std::string str(JNIEnv* e, jstring s) {
  const char* c = e->GetStringUTFChars(s, nullptr);
  std::string out(c);
  e->ReleaseStringUTFChars(s, c);
  return out;
}
static std::string name(const std::string& path) { return path.substr(path.rfind('/') + 1); }
static void touch(const std::string& path) {
  if (FILE* f = std::fopen(path.c_str(), "wb")) std::fclose(f);
}

#define CORE(type, what) extern "C" JNIEXPORT type JNICALL Java_com_lacajadeark_Core_##what
CORE(jboolean, start)(JNIEnv* e, jclass, jstring rom, jstring, jstring) { note("start " + name(str(e, rom))); g_state = 1; return JNI_TRUE; }
CORE(void, stop)(JNIEnv*, jclass) { note("stop"); g_state = 0; }
CORE(void, pause)(JNIEnv*, jclass, jboolean on) { note(on ? "pause" : "go"); if (g_state) g_state = on ? 2 : 1; }
CORE(void, setSurface)(JNIEnv*, jclass, jobject) {}
CORE(void, setButtons)(JNIEnv*, jclass, jint mask) { note("buttons " + std::to_string(mask)); }
CORE(void, setSpeed)(JNIEnv*, jclass, jint n) { note("speed " + std::to_string(n)); }
CORE(void, setRewind)(JNIEnv*, jclass, jboolean on) { note(on ? "rewind" : "forward"); }
CORE(void, setFastForwardVolume)(JNIEnv*, jclass, jint) {}
CORE(void, setAutosavePrefix)(JNIEnv*, jclass, jstring) {}
CORE(void, setAutosave)(JNIEnv*, jclass, jboolean) {}
CORE(jboolean, saveState)(JNIEnv* e, jclass, jstring p) {
  note("save " + name(str(e, p)));
  touch(str(e, p));
  touch(str(e, p) + ".sram");
  return JNI_TRUE;
}
CORE(jboolean, loadState)(JNIEnv* e, jclass, jstring p) { note("load " + name(str(e, p))); return JNI_TRUE; }
CORE(jboolean, reset)(JNIEnv*, jclass) { note("reset"); return JNI_TRUE; }
CORE(jint, state)(JNIEnv*, jclass) { return g_state; }
CORE(jfloatArray, stats)(JNIEnv* e, jclass) { return e->NewFloatArray(7); }
// The language is the first letter of the file.
CORE(jstring, look)(JNIEnv* e, jclass, jstring p) {
  FILE* f = std::fopen(str(e, p).c_str(), "rb");
  const int c = f ? std::fgetc(f) : 0;
  if (f) std::fclose(f);
  return e->NewStringUTF(c == 's' ? "es" : c == 'e' ? "en" : "");
}
CORE(jstring, game)(JNIEnv* e, jclass) { return e->NewStringUTF(""); }
CORE(jbyteArray, pixels)(JNIEnv*, jclass, jstring) { return nullptr; }
CORE(jboolean, shadersAvailable)(JNIEnv*, jclass) { return JNI_TRUE; }
CORE(void, setShader)(JNIEnv* e, jclass, jstring p) { note("shader " + name(str(e, p))); }
