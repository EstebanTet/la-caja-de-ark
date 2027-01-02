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
CORE(jboolean, theme)(JNIEnv* e, jclass, jstring rom, jstring, jstring, jstring) { note("theme " + name(str(e, rom))); return JNI_TRUE; }
CORE(void, play)(JNIEnv*, jclass, jint song, jint until) { note("play " + std::to_string(song) + " " + std::to_string(until)); }
CORE(void, hold)(JNIEnv*, jclass, jboolean on) { note(on ? "hold" : "on"); }
CORE(void, until)(JNIEnv*, jclass, jint ms) { note("until " + std::to_string(ms)); }
CORE(void, seek)(JNIEnv*, jclass, jint ms) { note("seek " + std::to_string(ms)); }
CORE(jintArray, sounding)(JNIEnv* e, jclass) { return e->NewIntArray(20); }
CORE(jstring, songs)(JNIEnv* e, jclass) {
  std::string all;
  for (int i = 0; i < 59; ++i) all += "60000\t10000\n";
  return e->NewStringUTF(all.c_str());
}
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
CORE(jint, act)(JNIEnv*, jclass, jint what, jint thing) { note("act " + std::to_string(what) + " " + std::to_string(thing)); return thing == 99 ? 2 : 0; }
CORE(void, setEase)(JNIEnv*, jclass, jint which) { note("ease " + std::to_string(which)); }
CORE(void, setClimb)(JNIEnv*, jclass, jint how) { note("climb " + std::to_string(how)); }
CORE(void, setTelling)(JNIEnv*, jclass, jint speed, jboolean mute) { note("telling " + std::to_string(speed) + (mute ? " mute" : "")); }
CORE(void, setPainted)(JNIEnv*, jclass, jboolean on) { note(on ? "painted" : "not painted"); }
CORE(void, setSheets)(JNIEnv*, jclass, jbyteArray, jobjectArray) {}
CORE(void, setCrowd)(JNIEnv* e, jclass, jbyteArray list, jobjectArray files) { note("crowd " + std::to_string(e->GetArrayLength(files))); }
CORE(void, setVideo)(JNIEnv* e, jclass, jbyteArray, jobjectArray files) { note("video " + std::to_string(e->GetArrayLength(files))); }
CORE(void, setReel)(JNIEnv* e, jclass, jbyteArray, jobjectArray files) { note("reel " + std::to_string(e->GetArrayLength(files))); }
CORE(void, setHero)(JNIEnv* e, jclass, jbyteArray list, jobjectArray files) { note("hero " + std::to_string(e->GetArrayLength(files))); }
CORE(void, setDressed)(JNIEnv*, jclass, jboolean on) { note(on ? "dressed" : "undressed"); }
CORE(jint, lostPictures)(JNIEnv*, jclass) { return 0; }
CORE(void, setLetters)(JNIEnv*, jclass, jint size) { note("letters " + std::to_string(size)); }
CORE(void, mend)(JNIEnv* e, jclass, jbyteArray list) { note("mend " + std::to_string(e->GetArrayLength(list) > 1000)); }
CORE(void, setMended)(JNIEnv*, jclass, jboolean on) { note(on ? "mended" : "not mended"); }
CORE(void, setWindows)(JNIEnv*, jclass, jint kind, jint, jint, jint, jint, jint ink) { note("windows " + std::to_string(kind) + " " + std::to_string(ink)); }
CORE(void, setFace)(JNIEnv* e, jclass, jbyteArray much, jintArray) { note("face " + std::to_string(e->GetArrayLength(much) > 0)); }
CORE(void, setBoard)(JNIEnv* e, jclass, jintArray p) { note("board " + std::to_string(e->GetArrayLength(p))); }
CORE(jint, signs)(JNIEnv*, jclass) { return g_state ? std::atoi(std::getenv("ARK_FAKE_SIGNS") ? std::getenv("ARK_FAKE_SIGNS") : "19") : 0; }
CORE(void, setWide)(JNIEnv*, jclass, jboolean on) { note(on ? "wide" : "narrow"); }
CORE(void, setHandy)(JNIEnv*, jclass, jboolean) {}
CORE(jboolean, wide)(JNIEnv*, jclass) { return JNI_FALSE; }
CORE(void, setFine)(JNIEnv*, jclass, jint n) { note("fine " + std::to_string(n)); }
CORE(jstring, tell)(JNIEnv* e, jclass, jint) { return e->NewStringUTF("0\t4\t0\t0\t0\t0\tUn texto"); }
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
CORE(jstring, game)(JNIEnv* e, jclass) { return e->NewStringUTF(g_state ? "l\tes\ns\t1\t0\t1\t1\t3\t20\t28\t0\t38\t5\t16\na\t0\t128\t0\nv\t4\t0\t9\t5\t3\ni\t0\t0\t16\t2\tBulbo\ni\t0\t1\t48\t1\tAloe\ni\t1\t0\t128\t1\tCetro\ni\t3\t0\t1\t2\tAnillo\n" : ""); }
CORE(jstring, paths)(JNIEnv* e, jclass) { return e->NewStringUTF(""); }
CORE(jstring, heard)(JNIEnv* e, jobject) { return e->NewStringUTF(""); }
CORE(jstring, about)(JNIEnv* e, jobject, jstring) { return e->NewStringUTF(""); }
CORE(jbyteArray, pixels)(JNIEnv*, jclass, jstring) { return nullptr; }
CORE(jboolean, shadersAvailable)(JNIEnv*, jclass) { return JNI_TRUE; }
CORE(void, setSmooth)(JNIEnv*, jclass, jboolean on) { note(on ? "smooth" : "not smooth"); }
CORE(jboolean, shaderTooMuch)(JNIEnv*, jclass) { return JNI_FALSE; }
CORE(void, setShader)(JNIEnv* e, jclass, jstring p) { note("shader " + name(str(e, p))); }
