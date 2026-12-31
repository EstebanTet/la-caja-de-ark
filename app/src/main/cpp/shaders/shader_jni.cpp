/* The shader module as Core.kt sees it. */
#include <jni.h>

#include <string>

#include "shader_output.h"

extern "C" {

JNIEXPORT jboolean JNICALL
Java_com_lacajadeark_Core_shadersAvailable(JNIEnv*, jclass) {
  return dsnes_shader::available() ? JNI_TRUE : JNI_FALSE;
}

/* path = "" turns shaders off. */
JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setShader(JNIEnv* env, jclass, jstring path) {
  const char* chars = env->GetStringUTFChars(path, nullptr);
  dsnes_shader::setPreset(chars ? chars : "");
  if (chars) env->ReleaseStringUTFChars(path, chars);
}

JNIEXPORT void JNICALL
Java_com_lacajadeark_Core_setSmooth(JNIEnv*, jclass, jboolean on) {
  dsnes_shader::setSmooth(on == JNI_TRUE);
}

/* This machine cannot keep up with the preset in use. */
JNIEXPORT jboolean JNICALL
Java_com_lacajadeark_Core_shaderTooMuch(JNIEnv*, jclass) {
  return dsnes_shader::tooMuch() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jint JNICALL
Java_com_lacajadeark_Core_lostPictures(JNIEnv*, jclass) { return dsnes_shader::lost(); }

}  // extern "C"
