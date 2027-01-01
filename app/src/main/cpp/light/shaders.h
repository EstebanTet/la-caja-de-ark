// The programs of light_gl.h. GLSL ES 3.00.
#pragma once

namespace ark_light {

inline const char* const kVertex = R"(#version 300 es
out vec2 at;
void main() {
  vec2 p = vec2(gl_VertexID == 1 ? 3. : -1., gl_VertexID == 2 ? 3. : -1.);
  at = p * .5 + .5;
  gl_Position = vec4(p, 0., 1.);
})";

inline const char* const kHead = "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\nin vec2 at;\n";

/// Twice as big by looking at which neighbours are the same (Scale2x). The tag, in the alpha, goes along.
inline const char* const kTwice = R"(
uniform sampler2D from;
out vec4 to;
void main() {
  ivec2 q = ivec2(gl_FragCoord.xy), p = q >> 1, o = (q & 1) * 2 - 1, m = textureSize(from, 0) - 1;
  vec4 P = texelFetch(from, p, 0);
  vec3 a = texelFetch(from, clamp(p + ivec2(o.x, 0), ivec2(0), m), 0).rgb, b = texelFetch(from, clamp(p + ivec2(0, o.y), ivec2(0), m), 0).rgb;
  vec3 c = texelFetch(from, clamp(p - ivec2(o.x, 0), ivec2(0), m), 0).rgb, d = texelFetch(from, clamp(p - ivec2(0, o.y), ivec2(0), m), 0).rgb;
  to = P;
  if (a == b && a != d && b != c) to = texelFetch(from, clamp(p + ivec2(o.x, 0), ivec2(0), m), 0);
})";

/// What the network makes of that: it chooses, for each point, how much of those near it to take. The tag becomes what the
/// light wants: 0, .2 and .28 (nothing at all) ground, .5 actor, 1 written over.
inline const char* const kDrawn = R"(
uniform sampler2D big, f0, f1, f2, f3;
layout(std140) uniform Numbers { vec4 W[816]; };
out vec4 to;
vec3 c = vec3(0.);
void main() {
  ivec2 q = ivec2(gl_FragCoord.xy), p = q >> 2, m = textureSize(big, 0) - 1;
  vec4 e = texelFetch(big, q, 0);
  int tag = int(e.a * 255. + .5) & 15, k = ((q.y & 3) * 4 + (q.x & 3)) * 51;
  vec4 a = W[k + 48], b = W[k + 49], d = W[k + 50];
  vec4 f[4] = vec4[4](texelFetch(f0, p, 0), texelFetch(f1, p, 0), texelFetch(f2, p, 0), texelFetch(f3, p, 0));
  for (int i = 0; i < 16; ++i, k += 3) {
    float v = f[i >> 2][i & 3];
    a += W[k] * v;
    b += W[k + 1] * v;
    d += W[k + 2] * v;
  }
  a.x += 3.;
  float top = max(max(max(a.x, a.y), max(a.z, a.w)), max(max(max(b.x, b.y), max(b.z, b.w)), d.x));
  a = exp((a - top) * 3.);  // kChoice in enlarge.h
  b = exp((b - top) * 3.);
  d.x = exp((d.x - top) * 3.);
#define NEAR(x, y, w) c += texelFetch(big, clamp(q + ivec2(x, y), ivec2(0), m), 0).rgb * (w)
  c += e.rgb * a.x;
  NEAR(0, -1, a.y); NEAR(0, 1, a.z); NEAR(-1, 0, a.w); NEAR(1, 0, b.x);
  NEAR(0, -2, b.y); NEAR(0, 2, b.z); NEAR(-2, 0, b.w); NEAR(2, 0, d.x);
  c = c / (dot(a, vec4(1.)) + dot(b, vec4(1.)) + d.x) + d.yzw * .3;
  to = vec4(c, tag == 3 || tag == 8 || tag == 0 ? 1. : tag == 5 || tag == 6 ? .5 : tag == 2 || tag == 4 ? .2 : tag == 7 ? .28 : 0.);
})";

/// What lets the ground through comes with the few points of the console, and half of them only to mix colours: here as
/// if it were drawn with a soft brush (a cubic spline, in four readings that the card already mixes).
#define ARK_SOFT R"(
vec4 soft(sampler2D s, vec2 at) {
  vec2 size = vec2(textureSize(s, 0)), p = at * size - .5, f = fract(p), i = p - f;
  vec2 a = (1. - f) * (1. - f) * (1. - f) / 6., b = (4. - 6. * f * f + 3. * f * f * f) / 6., d = f * f * f / 6., c = 1. - a - b - d;
  vec2 l = a + b, r = c + d, x = (i - .5 + b / l) / size, y = (i + 1.5 + d / r) / size;
  return (texture(s, x) * l.x + texture(s, vec2(y.x, x.y)) * r.x) * l.y + (texture(s, vec2(x.x, y.y)) * l.x + texture(s, y) * r.x) * r.y;
}
)"

/// The ground that somebody has painted again, instead of what the network made of it. It is seen up to the edge of who
/// stands on it, softly.
inline const char* const kDressed = R"(
uniform sampler2D drawn, big, cells, more, blocks;
uniform vec3 gain, less;
uniform float ran;  // how far the water has run
out vec4 to;
)" ARK_SOFT R"(
vec4 art(ivec4 c, ivec2 in_) { return texelFetch(blocks, c.xy * 64 + in_, 0); }  // it can be seen through
ivec2 inside(ivec4 c, ivec2 q) { return ivec2(c.z & 15, c.z >> 4) * 4 + (q & 3); }
// The same water, from further up: that of the block above if there is more there, or the same block again.
vec4 above(ivec4 c, ivec2 q, int up) {
  ivec2 p = q - ivec2(0, up);
  if (p.y >= 0) {
    ivec4 d = ivec4(texelFetch(cells, p >> 2, 0) * 255. + .5);
    if (d.a > 127) return art(d, inside(d, p));
  }
  ivec2 i = inside(c, q);
  return art(c, ivec2(i.x, (i.y - up) & 63));
}
vec4 gone(ivec4 c, ivec2 q, float up) { return mix(above(c, q, int(up)), above(c, q, int(up) + 1), fract(up)); }
void main() {
  ivec2 q = ivec2(gl_FragCoord.xy), most = textureSize(big, 0) - 1;
  to = texelFetch(drawn, q, 0);
  ivec4 c = ivec4(texelFetch(cells, q >> 2, 0) * 255. + .5);
  if (c.a == 0) return;
  float much = 0.;
  for (int y = -1; y <= 1; ++y) {
    for (int x = -1; x <= 1; ++x) {
      ivec2 n = clamp(q + ivec2(x, y), ivec2(0), most);
      int tag = int(texelFetch(big, n, 0).a * 255. + .5) & 15;
      if ((tag == 1 || tag == 2 || tag == 7) && texelFetch(cells, n >> 2, 0).a > 0.) much += 1.;
    }
  }
  if (much == 0.) return;
  vec4 d;
  if (c.a > 127) {
    // Twice, each one fading before it has to begin again.
    float t = fract(ran / 12.), u = fract(t + .5);
    d = mix(gone(c, q, t * 48.), gone(c, q, u * 48.), abs(t * 2. - 1.));
  } else {
    d = art(c, inside(c, q));
  }
  d.rgb = max(d.rgb * gain - less, 0.) + (soft(more, (vec2(q) + .5) / vec2(most + 1)).rgb * 255. - 128.) * 2. / 255.;
  to.rgb = mix(to.rgb, clamp(d.rgb, 0., 1.), much / 9. * d.a);
})";

/// Ark painted again, over a picture without him. What is in front of him has a soft edge.
inline const char* const kGuise = R"(
uniform sampler2D drawn, sheet, seen, how;
uniform ivec4 place;  // where it goes, and its size
uniform ivec2 from;
uniform vec4 box;     // the points round it
uniform int mirrored;
uniform vec3 gain, add;
uniform float sign;
uniform int other;
uniform vec3 painted[15], wears[15];
uniform int armed;
uniform vec3 arm[8];
const float kLight[8] = float[8](.06, .17, .29, .42, .53, .7, .87, 1.);  // of those colours in the cartridge, more or less
out vec4 to;
void main() {
  ivec2 q = ivec2(gl_FragCoord.xy), p = q - place.xy;
  to = texelFetch(drawn, q, 0);
  if (p.x < 0 || p.y < 0 || p.x >= place.z || p.y >= place.w) return;
  if (mirrored == 1) p.x = place.z - 1 - p.x;
  vec4 c = texelFetch(sheet, from + p, 0);
  if (c.a == 0.) return;
  bool his = armed == 0 || (int(c.a * 255. + .5) & 1) == 1;
  if (!his) {
    float light = dot(c.rgb, vec3(.299, .587, .114));
    vec3 is = arm[0];
    for (int i = 1; i < 8; ++i) is = mix(is, arm[i], clamp((light - kLight[i - 1]) / (kLight[i] - kLight[i - 1]), 0., 1.));
    c.rgb = is;
  } else if (other == 1) {
    vec3 more = vec3(0.);
    float all = 0.;
    for (int i = 0; i < 15; ++i) {
      vec3 e = c.rgb - painted[i];
      float w = 1. / (dot(e, e) + .0015);
      w *= w * w;
      more += (wears[i] - painted[i]) * w;
      all += w;
    }
    c.rgb = clamp(c.rgb + more / all, 0., 1.);
  }
  vec2 at = clamp((vec2(q) + .5) * .25 - box.xy, vec2(.5), box.zw - .5) / vec2(textureSize(seen, 0));
  vec4 s = texture(seen, at);
  float much = c.a * smoothstep(.3, .7, s.a);
  vec3 d = (his ? clamp(c.rgb * gain + add, 0., 1.) : c.rgb) * (texture(how, at).r * 255. / 128.) + sign * s.rgb;
  to.rgb = mix(to.rgb, clamp(d / max(s.a, .01), 0., 1.), much);
  if (much > .15) to.a = .5;
})";

/// Already big (the world in high definition): only the tag changes.
inline const char* const kAsItIs = R"(
uniform sampler2D from;
out vec4 to;
void main() {
  vec4 e = texelFetch(from, ivec2(gl_FragCoord.xy), 0);
  int tag = int(e.a * 255. + .5) & 15;
  to = vec4(e.rgb, tag == 3 || tag == 8 || tag == 0 ? 1. : tag == 5 || tag == 6 ? .5 : tag == 2 || tag == 4 ? .2 : tag == 7 ? .28 : 0.);
})";

/// A moment between the picture before and this one: each thing on its way. Where something has just gone away the one
/// before knows what there is.
inline const char* const kBetween = R"(
uniform sampler2D now, before, flow, haze;
uniform vec4 ground;    // how far back both backgrounds are now, in points of these textures
uniform vec4 rest;      // and how far on from the picture before
uniform int walked;     // which of them is walked on: where there is nothing at all, it is with it
uniform vec3 veil;      // where what is seen through is taken from, and whether it adds or takes away; 0: there is none
out vec4 to;
)" ARK_SOFT R"(
ivec2 most;
bool out_(vec2 p) { return any(lessThan(p, vec2(-.5))) || any(greaterThan(p, vec2(most) + .5)); }
vec4 one(sampler2D s, vec2 p) { return texelFetch(s, clamp(ivec2(floor(p + .5)), ivec2(0), most), 0); }
int kind(float a) { return a < .1 ? 0 : a < .24 ? 1 : a < .35 ? walked : 2; }
// A background there, without what belongs to others; a = 1 if it is not to be seen.
vec4 back(sampler2D s, vec2 p, int which) {
  if (out_(p)) return vec4(1.);
  vec4 near = one(s, p);
  if (kind(near.a) != which) return vec4(1.);
  ivec2 q = ivec2(floor(p));
  vec2 f = fract(p);
  vec4 sum = vec4(0.);
  for (int i = 0; i < 4; ++i) {
    ivec2 n = ivec2(i & 1, i >> 1);
    vec2 w = mix(1. - f, f, vec2(n));
    vec4 e = texelFetch(s, clamp(q + n, ivec2(0), most), 0);
    if (kind(e.a) == which) sum += vec4(e.rgb, 1.) * w.x * w.y;
  }
  return vec4(sum.rgb / sum.a, near.a);
}
void main() {
  most = textureSize(now, 0) - 1;
  vec2 p = floor(gl_FragCoord.xy);
  to = texelFetch(now, ivec2(p), 0);
  if (to.a > .8) return;
  vec4 v = texelFetch(flow, ivec2(p) >> 2, 0);
  if (v.r > 0.) {
    vec4 a = one(now, p + floor(v.rg * 255. + .5) - 128.);
    if (a.a > .35 && a.a < .8) {
      to = a;
      return;
    }
  }
  // What comes in by an edge is only in the other picture.
  vec4 b = back(now, p - ground.zw, 1);
  if (b.a > .8) b = back(now, p - ground.xy, 0);
  if (b.a > .8) b = back(before, p + rest.zw, 1);
  if (b.a > .8) b = back(before, p + rest.xy, 0);
  if (b.a < .8) to = b;
  if (veil.z != 0. && to.a < .35) {
    vec4 h = soft(haze, ((p + .5) * .25 + veil.xy) / vec2(textureSize(haze, 0)));
    to.rgb = clamp(to.rgb * h.a + h.rgb * veil.z, 0., 1.);
  }
})";

/// What gives light of its own: only what the game's lights are (scene.h), and spells; less by day. Small and soft.
inline const char* const kGlowing = R"(
uniform sampler2D from, mask;
uniform float day;
out vec4 to;
void main() {
  vec3 s = vec3(0.);
  ivec2 p = ivec2(gl_FragCoord.xy) * 2, m = textureSize(from, 0) - 1, k = textureSize(from, 0) / textureSize(mask, 0);
  for (int i = 0; i < 4; ++i) {
    ivec2 q = p + ivec2(i & 1, i >> 1);
    vec3 c = texelFetch(from, min(q * k, m), 0).rgb;
    s += c * c * texelFetch(mask, min(q, textureSize(mask, 0) - 1), 0).b;
  }
  to = vec4(s * .25 * mix(1., .3, day), 1.);
})";

/// Half the size: 4 points of the bigger one, softly.
inline const char* const kLess = R"(
uniform sampler2D from;
out vec4 to;
void main() {
  vec2 d = 1. / vec2(textureSize(from, 0));
  to = .25 * (texture(from, at + d * vec2(-1., -1.)) + texture(from, at + d * vec2(1., -1.)) + texture(from, at + d * vec2(-1., 1.)) + texture(from, at + d));
})";

/// One way of a soft blur.
inline const char* const kSoft = R"(
uniform sampler2D from;
uniform vec2 way;
out vec4 to;
void main() {
  vec2 d = way / vec2(textureSize(from, 0));
  to = texture(from, at) * .227 + (texture(from, at + d * 1.385) + texture(from, at - d * 1.385)) * .3162 + (texture(from, at + d * 3.231) + texture(from, at - d * 3.231)) * .0703;
})";

/// The pools of light of the lamps and, in the alpha, the shadow in them of whoever stands there. As big as the console's.
inline const char* const kPools = R"(
uniform sampler2D shade, flow;
uniform float time;
uniform vec2 size;
uniform int lamps;
uniform vec4 lampAt[10], lampIs[10];  // x, y, how much, whether it flickers; colour
out vec4 to;
void main() {
  vec2 here = at * size, on = at + (texture(flow, at).ba * 255. - 128.) * .25 / size;
  float actor = smoothstep(.3, .6, texture(shade, on).r);
  vec3 light = vec3(0.);
  // Each lamp by itself: a pool of light on the floor below it, and the shadows of who stands in it, away from the lamp.
  float shaded = 0.;
  for (int i = 0; i < lamps; ++i) {
    vec4 l = lampAt[i];
    vec2 way = l.xy + vec2(0., 14.) - here;  // it hangs: its light falls a bit further down
    way.y *= way.y > 0. ? 1.7 : 1.15;        // and less up the wall
    float far = length(way);
    float fall = smoothstep(140., 0., far);
    if (fall <= 0.) continue;
    float fire = 1. + l.w * (.10 * sin(time * 9.1 + float(i) * 2.) + .07 * sin(time * 14.7 + l.x) + .05 * sin(time * 23.));
    // From here towards the lamp: whoever has the feet in between.
    vec2 foot = l.xy + vec2(0., 20.) - here;
    float long_ = length(foot), hid = 0.;
    vec2 step_ = foot / max(long_, 1.);
    float much = min(long_ - 6., 44.);
    for (int j = 1; j <= 11; ++j) {
      float s = float(j) * 4.;
      if (s > much) break;
      hid = max(hid, textureLod(shade, on + step_ * s / size, 0.).a * (1. - s / 52.));
    }
    hid *= 1. - actor;
    shaded = max(shaded, smoothstep(.10, .55, hid) * smoothstep(0., .3, fall) * l.z);
    light += lampIs[i].rgb * (fall * fall * 1.7 * l.z * fire * (1. - .92 * smoothstep(.12, .55, hid)));
  }
  to = vec4(light, shaded);
})";

/// The light falls on the picture.
inline const char* const kLit = R"(
#define FALLS uniform vec4 falls[8]; uniform int fallen; \
float under(vec2 p) { \
  float u = 1.; \
  for (int i = 0; i < fallen; ++i) u *= 1. - .72 * smoothstep(1.2, .5, length((p - falls[i].xy) / (falls[i].z * vec2(1., .45)))); \
  return u; \
}
FALLS
uniform sampler2D drawn, shade, near, wide, flow, mask, pools;
uniform float day, open, time;
uniform vec2 size, scroll, hero;
uniform int lamps, windows;
uniform vec4 windowAt[4];  // left, right, sill, how much
out vec4 to;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3. - 2. * f);
  return mix(mix(hash(i), hash(i + vec2(1., 0.)), f.x), mix(hash(i + vec2(0., 1.)), hash(i + 1.), f.x), f.y);
}
// How bright it is there, or here if it is not of the same: the edge of who stands on the snow is no slope of the snow.
float bright(vec2 p, vec4 here) {
  vec4 c = textureLod(drawn, p, 0.);
  return sqrt(dot(mix(c.rgb, here.rgb, smoothstep(.02, .15, abs(c.a - here.a))), vec3(.3, .59, .11)));
}
void main() {
  vec4 e = texture(drawn, at);
  float over = smoothstep(.7, .9, e.a), actor = smoothstep(.3, .5, e.a) * (1. - over);
  vec3 c = pow(max(e.rgb, 0.), vec3(2.2));
  vec2 d = 1.5 / (size * 4.);
  // The drawing itself says how the ground goes up and down; actors are round.
  vec2 n = -3. * vec2(bright(at + vec2(d.x, 0.), e) - bright(at - vec2(d.x, 0.), e), bright(at + vec2(0., d.y), e) - bright(at - vec2(0., d.y), e));
  vec2 k = 2.5 / size;
  vec2 on = at + (texture(flow, at).ba * 255. - 128.) * .25 / size;  // the shades of this picture, on their way too
  vec2 r = -vec2(texture(shade, on + vec2(k.x, 0.)).r - texture(shade, on - vec2(k.x, 0.)).r, texture(shade, on + vec2(0., k.y)).r - texture(shade, on - vec2(0., k.y)).r);
  n = mix(n, r * 1.3 + n * .35, actor);
  n = clamp(n, -1., 1.);
  float dark = texture(shade, on).g * (1. - actor) * (lamps > 0 ? mix(.75, 1., day) : 1.);  // in the dark, the shadows are the lamps'
  vec2 sun = vec2(.65, -.75);
  float lean = clamp(1. + dot(n, sun) * mix(.45, .75, day), .35, mix(1.7, 1.3, actor));
  vec3 sky = mix(vec3(.50, .56, .82), mix(vec3(.62, .58, .60), vec3(.44, .54, .70), open), day);
  vec3 beam = mix(vec3(.20, .23, .36), mix(vec3(.52, .46, .36), vec3(.80, .68, .46), open), day);
  // Clouds pass over the open places, and go with the ground.
  vec2 place = at * size + scroll;
  float cloud = smoothstep(.30, .62, noise(place / 74. + time * .045) * .65 + noise(place / 31. - time * .03) * .35);
  beam *= mix(1., .55 + .6 * cloud, open * day);
  vec3 light = sky * (1. - .62 * dark) + beam * lean * (1. - dark);
  // The lamps, the fire, the lava: what shines colours what is around, from where it comes.
  vec2 g = 6. / size;
  vec3 w = texture(wide, at).rgb;
  vec3 lum = vec3(.33);
  vec2 from = vec2(dot(texture(wide, at + vec2(g.x, 0.)).rgb - texture(wide, at - vec2(g.x, 0.)).rgb, lum), dot(texture(wide, at + vec2(0., g.y)).rgb - texture(wide, at - vec2(0., g.y)).rgb, lum));
  float some = length(from);
  float face = some > 1e-5 ? clamp(1. + dot(n, from / some) * .8, .2, 1.8) : 1.;
  light += (w * 6. + texture(near, at).rgb * 2.5) * face * mix(1., .35, day);
  vec4 pool = texture(pools, at);
  light += pool.rgb * face * mix(1., .38, day);
  vec2 here = at * size;
  // The day through a window: its panes on the floor, leaning with the sun.
  for (int i = 0; i < windows; ++i) {
    vec4 l = windowAt[i];
    float down = here.y - l.z - 20.;
    if (down < -4. || down > 56.) continue;
    float wide_ = l.y - l.x, x = (here.x - l.x + down * .55) / wide_, soft = (1.5 + down * .07) / wide_;
    float in_ = smoothstep(-soft, soft, x) * smoothstep(1. + soft, 1. - soft, x) * smoothstep(-3., 2., down) * smoothstep(52., 30., down);
    vec2 bar = abs(fract(vec2(x * 3., down / 15.)) - .5);
    float pane = 1. - .45 * max(smoothstep(.40, .47, bar.x), smoothstep(.40, .47, bar.y));
    light += vec3(.95, .82, .58) * (in_ * pane * l.w * 1.5 * (1. - .8 * dark) * mix(1., .45, actor));
  }
  // In the dark he sees what is near him.
  vec2 v = (at - hero) * vec2(size.x / size.y, 1.2);
  light += vec3(.62, .46, .28) * exp(-dot(v, v) * 9.) * (1. - day) * step(0., hero.x);
  // Several lamps wash each other's shadows out; a little of the nearest stays, and where the feet touch.
  light *= (1. - .42 * pool.a * (1. - actor)) * (1. - .30 * dark);
  light *= mix(under(here), 1., max(actor, over));  // of who is in the air
  // White cloth is lit, but it is no lamp: only what shines goes over the top.
  vec3 done = c * light;
  float top = max(done.r, max(done.g, done.b)), lamp = texture(mask, at).b;
  if (top > .7) done *= mix((.7 + mix(.3, .16, actor) * (1. - exp((.7 - top) * mix(2., 3., actor)))) / top, 1., lamp);
  done += c * lamp * .5;
  vec3 o = mix(done, pow(max(e.rgb, 0.), vec3(2.2)), over);
  float left = 1. - over;
  to = vec4(o * left, left);  // the texts leave a hole: nothing blurred may have a bit of them
})";

/// What is so bright that it runs over: the lamps and what is against them.
inline const char* const kRuns = R"(
uniform sampler2D from, near;
out vec4 to;
void main() {
  vec4 c = texture(from, at);
  vec3 l = texture(near, at).rgb;
  float top = max(c.r, max(c.g, c.b)), lamp = smoothstep(.01, .12, max(l.r, max(l.g, l.b)));
  to = vec4(min(c.rgb * smoothstep(.45, 1.1, top) * lamp, vec3(4.)), c.a);
})";

/// The end: glow, sun rays, dust, colour; and the texts on top as they are.
inline const char* const kEnd = R"(
uniform sampler2D lit, drawn, softer, run, runs;
uniform float day, open, time;
uniform vec2 size, scroll, area;
out vec4 to;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
vec3 whole(vec4 c) { return c.rgb / max(c.a, .02); }
vec3 dust(vec2 p, float cell, float speed) {
  p += vec2(time * 5., -time * 3.) * speed;
  vec2 i = floor(p / cell);
  vec2 q = i + .2 + .6 * vec2(hash(i), hash(i + 7.));
  q += .15 * vec2(sin(time * .7 + hash(i + 3.) * 6.28), cos(time * .6 + hash(i + 5.) * 6.28));
  float d = length(p / cell - q) * cell, on = step(.72, hash(i + 11.)) * (.5 + .5 * sin(time * 1.3 + hash(i + 13.) * 6.28));
  return vec3(1., .85, .55) * on * exp(-d * d * 1.2) * .35;
}
void main() {
  // The middle of each point as it is and its edge to the size of the screen.
  vec2 much = size * 4., p = at * much, w = clamp(area / much, 1., 8.), i = floor(p - .5) + .5, f = clamp((p - i - .5) * w + .5, 0., 1.);
  vec2 q = (i + f) / much;
  vec3 o = whole(texture(lit, q));
  o += texture(run, at).rgb * .22 + texture(runs, at).rgb * .30;
  vec2 place = at * size;
  float t = (place.x * .8 + place.y * .55 + scroll.x * .25) / size.x;
  float ray = clamp(sin(t * 17. + time * .10) + sin(t * 31. - time * .07 + 1.) * .7 - .5, 0., 2.) * clamp(1.05 - at.y * 1.1 - at.x * .3, 0., 1.);
  float air = smoothstep(.0, .06, dot(whole(texture(softer, at)), vec3(.33)));  // in the black round a room there is nothing
  o += vec3(1., .86, .55) * ray * .075 * open * air;
  o += (dust(place + scroll, 46., 1.) + dust(place + scroll * 1.25 + 90., 71., 1.7)) * air;
  vec2 v = (at - .5) / .78;
  o *= 1. - mix(.55, .38, day) * pow(dot(v, v), 1.2);
  o = o * (1. + o / 5.) / (1. + o * .5) * 1.10;
  o = pow(clamp(o, 0., 1.), vec3(1. / 2.2));
  o = clamp((o - .5) * 1.06 + .5, 0., 1.);
  vec4 e = texture(drawn, q);
  to = vec4(mix(o, e.rgb, smoothstep(.55, .95, e.a)), 1.);
})";

/// Only bigger, without the light.
inline const char* const kPlain = R"(
#define FALLS uniform vec4 falls[8]; uniform int fallen; \
float under(vec2 p) { \
  float u = 1.; \
  for (int i = 0; i < fallen; ++i) u *= 1. - .72 * smoothstep(1.2, .5, length((p - falls[i].xy) / (falls[i].z * vec2(1., .45)))); \
  return u; \
}
FALLS
uniform vec2 size;
uniform sampler2D drawn;
uniform vec2 area;
out vec4 to;
void main() {
  vec2 much = vec2(textureSize(drawn, 0)), p = at * much, w = clamp(area / much, 1., 8.), i = floor(p - .5) + .5, f = clamp((p - i - .5) * w + .5, 0., 1.);
  vec4 e = texture(drawn, (i + f) / much);
  to = vec4(e.rgb * mix(under(at * size), 1., smoothstep(.3, .5, e.a)), 1.);
})";

/// A picture of the introduction (Plate), which has its colour already as much as its alpha.
inline const char* const kPlate = R"(
uniform sampler2D art, grid, wave;
uniform vec4 box, part;  // where, of 256 x 224, and which part
uniform vec3 about;      // and turned
uniform float squeeze;   // how much wider than high is a point, for what has to be round
uniform vec3 gain, less;
uniform vec2 how;        // whether there is a grid, and a wave
uniform float much, adds;
out vec4 to;
void main() {
  vec2 p = at * vec2(256., 224.), q = p - about.xy;
  float c = cos(about.z), s = sin(about.z);
  q.x *= squeeze;
  p = about.xy + vec2(c * q.x + s * q.y, c * q.y - s * q.x);
  vec2 u = (p - box.xy) / box.zw, d = fwidth(u), e = smoothstep(vec2(0.), d, u) * smoothstep(vec2(0.), d, 1. - u);
  vec2 g = clamp(u, 0., 1.);
  if (how.y > 0.) u.x += (texture(wave, vec2(.5, at.y)).r * 255. - 128.) / 32. / box.z;
  vec4 a = texture(art, part.xy + clamp(u, 0., 1.) * part.zw);
  vec3 k = gain;
  if (how.x > 0.) k *= texture(grid, g).rgb * 255. / 128.;
  to = vec4(max(a.rgb * k - less * a.a, 0.), a.a * (1. - adds)) * (e.x * e.y * much);
})";

/// The window with letters, over the picture: 4 points of it are about one of the screen.
inline const char* const kSaid = R"(
uniform sampler2D drawn;
uniform vec2 area;
uniform float bare;  // the points of the console as they are, even in size
out vec4 to;
void main() {
  if (bare > 0.) {
    to = vec4(0.);
    for (int i = 0; i < 16; ++i) {
      vec4 e = texture(drawn, at + (vec2(i & 3, i >> 2) * .25 - .375) / area);
      to += e.a * 255. > 2. ? vec4(e.rgb, 1.) * .0625 : vec4(0.);
    }
    return;
  }
  vec2 d = vec2(textureSize(drawn, 0)) / area * .25 / vec2(textureSize(drawn, 0));
  // Nothing (black, and said to be ground) lets the picture through; the edge of a letter, half.
  to = vec4(0.);
  for (int i = 0; i < 4; ++i) {
    vec4 e = texture(drawn, at + d * vec2(i & 1, i >> 1) * 2. - d);
    float a = smoothstep(.3, .7, e.a);
    to += vec4(e.rgb * a, a) * .25;
  }
})";

/// The letters of another kind, over the window.
inline const char* const kOverSaid = R"(
uniform sampler2D drawn;
uniform vec2 area;
uniform vec4 part;  // of the picture: where it begins, and how much
out vec4 to;
void main() {
  vec2 d = .25 / area;
  to = vec4(0.);
  for (int i = 0; i < 4; ++i) to += texture(drawn, part.xy + (at + d * vec2(i & 1, i >> 1) * 2. - d) * part.zw) * .25;
})";

}  // namespace ark_light
