// The picture as an old video tape shows it while it runs back: bands of noise that go up, rows out of their place, colours that
// do not keep up, and the two arrows. Drawn over the last thing that goes to the window. GLSL ES 3.00.
#pragma once

#include <GLES3/gl3.h>

#include <string>

#include "shaders.h"

namespace ark_light {

inline const char* const kTape = R"(
uniform sampler2D from;
uniform vec2 area;     // of the window, in pixels
uniform float now;     // seconds
uniform float side;    // what is left empty at each side of the picture, 0 to .5
out vec4 to;
float some(vec2 p) { p = fract(p * vec2(.1031, .1030)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y) * p.x * 7.13); }
float soft(float y, float t) { float i = floor(y), f = fract(y); f = f * f * (3. - 2. * f); return mix(some(vec2(i, t)), some(vec2(i + 1., t)), f); }
// How far inside one arrow pointing to the left [p] is: its point at 0, its back at 1, and as high as it is long.
float arrow(vec2 p) { return min((p.x - abs(p.y) * 1.72) * .5, 1. - p.x); }
void main() {
  vec2 p = vec2(at.x, 1. - at.y);
  float row = floor(p.y * 240.), beat = floor(now * 25.);
  // Three bands, each at its own pace, always upwards.
  float band = 0.;
  for (int i = 0; i < 3; ++i) {
    float k = float(i), y = fract(k * .37 + .2 - now * (.55 + .13 * k)) * 1.3 - .15, h = .035 + .02 * k;
    band = max(band, 1. - smoothstep(h * .4, h, abs(p.y - y)));
  }
  float off = (soft(row * .11, beat) - .5) * .006 + (some(vec2(row, beat)) - .5) * .0022;
  off += band * ((soft(row * .5, beat + 7.) - .5) * .09 - .012);
  off += smoothstep(.955, 1., p.y) * (.03 + .03 * some(vec2(row, beat)));
  vec2 q = vec2(p.x + off, p.y);
  float wide = .0035 + band * .006;
  vec3 a = texture(from, q).rgb;
  vec3 c = vec3(texture(from, q + vec2(wide, 0.)).r, a.g, texture(from, q - vec2(wide, 0.)).b);
  float grey = dot(a, vec3(.299, .587, .114));
  c = mix(vec3(grey), c, .62) * vec3(.98, 1.0, 1.04) + .03;
  // Snow: short dashes lying along the rows.
  float dash = some(vec2(floor(p.x * 150. + some(vec2(row, beat)) * 90.), row * 3. + beat * 17.));
  float snow = step(1. - .3 * band, dash) * .7 + step(.9986, dash) * .45;
  c = mix(c, vec3(.92), snow * (.55 + .45 * some(vec2(row, beat + 3.))));
  c *= .93 + .07 * cos(p.y * 480. * 3.14159);
  if (p.x < side || p.x > 1. - side) c = vec3(0.);
  // The two arrows, up on the left, on and off as in a player.
  float u = area.y * .058;
  vec2 m = (vec2(p.x - side, p.y) * area - vec2(1.5 * u, 2.1 * u)) / u;
  float on = step(fract(now * 1.25), .78);
  float fine = 1.5 / u;
  for (int i = 1; i >= 0; --i) {
    vec2 s = m - float(i) * .09;
    float d = max(arrow(vec2(s.x, s.y * 1.)), arrow(vec2(s.x - 1.08, s.y)));
    c = mix(c, i == 1 ? vec3(0.) : vec3(1.), smoothstep(-fine * .5, fine * .5, d) * on * (i == 1 ? .6 : .96));
  }
  to = vec4(c, 1.);
})";

/// Needs the context of the window. Everything it makes goes with it.
class Tape {
 public:
  /// [from], of [w] x [h] with its first line at 0, on the window of [outW] x [outH]. False if this GPU cannot.
  bool draw(GLuint from, int w, int h, GLenum filter, int outW, int outH, float seconds, float side) {
    if (state_ < 0 || (state_ == 0 && !begin())) return false;
    if (outW != w_ || outH != h_) {
      glBindTexture(GL_TEXTURE_2D, texture_);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, outW, outH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
      for (GLenum k : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, k, GL_LINEAR);
      for (GLenum k : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, k, GL_CLAMP_TO_EDGE);
      glBindFramebuffer(GL_FRAMEBUFFER, buffer_);
      glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture_, 0);
      w_ = outW, h_ = outH;
    }
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, from);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, buffer_);
    glBlitFramebuffer(0, 0, w, h, 0, 0, outW, outH, GL_COLOR_BUFFER_BIT, filter);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, outW, outH);
    glUseProgram(program_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glBindSampler(0, 0);
    glUniform1i(glGetUniformLocation(program_, "from"), 0);
    glUniform2f(glGetUniformLocation(program_, "area"), (float)outW, (float)outH);
    glUniform1f(glGetUniformLocation(program_, "now"), seconds);
    glUniform1f(glGetUniformLocation(program_, "side"), side);
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    return true;
  }

  void release() {
    if (program_) glDeleteProgram(program_);
    if (texture_) glDeleteTextures(1, &texture_);
    if (buffer_) glDeleteFramebuffers(1, &buffer_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    *this = Tape();
  }

 private:
  bool begin() {
    state_ = -1;
    program_ = glCreateProgram();
    const std::string drawn = std::string(kHead) + kTape;
    for (const auto& [kind, text] : {std::pair<GLenum, const char*>{GL_VERTEX_SHADER, kVertex}, {GL_FRAGMENT_SHADER, drawn.c_str()}}) {
      const GLuint s = glCreateShader(kind);
      glShaderSource(s, 1, &text, nullptr);
      glCompileShader(s);
      glAttachShader(program_, s);
      glDeleteShader(s);
    }
    glLinkProgram(program_);
    GLint ok = 0;
    glGetProgramiv(program_, GL_LINK_STATUS, &ok);
    if (!ok) return false;
    glGenTextures(1, &texture_);
    glGenFramebuffers(1, &buffer_);
    glGenVertexArrays(1, &vao_);
    state_ = 1;
    return true;
  }

  GLuint program_ = 0, texture_ = 0, buffer_ = 0, vao_ = 0;
  int w_ = 0, h_ = 0, state_ = 0;  // -1: it cannot
};

}  // namespace ark_light
