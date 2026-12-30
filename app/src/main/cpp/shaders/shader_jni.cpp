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

}  // extern "C"
