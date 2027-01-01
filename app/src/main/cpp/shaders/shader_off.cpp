/* Stands in for shader_output.cpp when the build has no shader module (-DDSNES_SHADERS=OFF),
   so the JNI entry points the Kotlin side calls still resolve. */
#include "shader_output.h"

namespace dsnes_shader {

bool available() { return false; }
void setPreset(const std::string&) {}
bool presetSet() { return false; }
bool setWindow(ANativeWindow*) { return false; }
bool ownsWindow() { return false; }
void tell(const ark_light::Moment&) {}
bool wantsTags() { return false; }
void setSmooth(bool) {}
void setSheets(std::function<std::shared_ptr<const std::vector<uint32_t>>(int)>) {}
void setGuises(std::function<std::shared_ptr<const std::vector<uint32_t>>(int)>) {}
void setArts(std::function<std::shared_ptr<const ark_light::Over>(int)>) {}
bool tooMuch() { return false; }
int lost() { return -1; }
void submit(const uint32_t*, unsigned, unsigned, size_t) {}
bool setBottomWindow(ANativeWindow*) { return false; }
void submitBottom(AHardwareBuffer*) {}

}  // namespace dsnes_shader
