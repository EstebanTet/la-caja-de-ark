// The picture of the game drawn again: four times bigger, by a small neural network that has learnt how its art is
// enlarged with a thin line (net.h, tools/taller/red.py), and with light: shadows, lamps, glow.
// Plain OpenGL ES 3, all on the render thread: whoever uses it has the context and the framebuffer.
#pragma once

#include <GLES3/gl3.h>

#include <algorithm>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "moment.h"
#include "net.h"
#include "scene.h"
#include "shaders.h"

namespace ark_light {

class Light {
 public:
  ~Light() { release(); }

  /// False if this GPU cannot: then nothing is drawn and it must be done another way.
  bool ready() {
    if (state_ == 0) state_ = build() ? 1 : -1;
    return state_ > 0;
  }

  /// The next picture, with its tags, [w] x [h].
  void take(const uint32_t* picture, unsigned w, unsigned h, const Moment& m, bool light) {
    if (!ready()) return;
    begin();
    const unsigned t = m.times < 1 ? 1 : m.times;
    const bool first = w != w_ || h != h_ || t != times_;
    if (first) size(w, h, t);
    moment_ = m;
    moment_.moves = m.moves && !m.cut && !first && t == 1 && m.actors.size() == (size_t)w * h * 4;
    std::swap(drawn_, before_);
    load(source_, w, h, picture);
    if (t == 1) {
      enlarge(source_, twice_, layer_, drawn_);
      if (m.dress) dress(*m.dress);
      if (m.haze && m.haze->points.size() == (size_t)w * h) load(haze_, w, h, m.haze->points.data());
      guises(m.guises);
    } else {
      pass(drawn_, kAsItIsAt, {&source_});
    }
    take(m.words);
    people_.clear();
    if (!m.guises.empty() && t == 1) {  // they are there, although not in the picture
      whose_.assign((size_t)w * h, 0);
      withHim_.assign(picture, picture + (size_t)w * h);
      for (const auto& one : m.guises) {
        const Guise& g = *one;
        if (g.thing) continue;
        for (int y = 0; y < g.rows; ++y) {
          for (int x = 0; x < g.columns; ++x) {
            uint32_t& p = withHim_[(size_t)(g.top + y) * w + g.left + x];
            if (!g.covers[(size_t)y * g.columns + x]) continue;
            p = (p & 0xffffff) | 5u << 24;
            whose_[(size_t)(g.top + y) * w + g.left + x] = (uint8_t)(people_.size() + 1);
          }
        }
        people_.push_back({g.left, g.top, g.left + g.columns, g.top + g.rows});
      }
      picture = withHim_.data();
    }
    if (m.haze && t == 1 && m.haze->points.size() == (size_t)w * h) {  // and so is what is seen through
      if (picture != withHim_.data()) withHim_.assign(picture, picture + (size_t)w * h), picture = withHim_.data();
      for (size_t i = 0; i < withHim_.size(); ++i) {
        uint32_t& c = withHim_[i];
        const uint32_t a = m.haze->points[i], tag = c >> 24 & 15;
        if (!(a & 0xffffff) || (tag != 1 && tag != 2 && tag != 7)) continue;
        uint32_t to = c & 0xff000000;
        for (int k = 0; k < 24; k += 8) to |= (uint32_t)std::min(std::max((int)(c >> k & 255) * (int)(a >> 24) / 255 + (m.haze->less ? -1 : 1) * (int)(a >> k & 255), 0), 255) << k;
        c = to;
      }
    }
    scene_.look(picture, w, h, t, m.cut, m.glows, m.falls, people_.empty() ? nullptr : whose_.data(), people_, m.bright);
    if (!light || m.flat) return;
    load(mask_, scene_.width, scene_.height, reinterpret_cast<const uint32_t*>(scene_.mask.data()));
    softly(mask_, shade_, shadeB_, .55f);
    {
      const GLuint p = program_[kGlowingAt];
      use(p, glow_[0]);
      bind(0, t == 1 ? source_.tex[0] : drawn_.tex[0], p, "from");
      bind(1, mask_.tex[0], p, "mask");
      glUniform1f(where(p, "day"), scene_.day);
      triangle();
    }
    for (int i = 1; i < 4; ++i) pass(glow_[i], kLessAt, {&glow_[i - 1]});
    softly(glow_[1], glowNear_, glowNearB_, 1);
    softly(glow_[3], glowWide_, glowWideB_, 1);
    softly(glowWide_, glowWide_, glowWideB_, 1.6f);
  }

  /// Whoever has the sheets: the points of one, 2048 x 2048, or nothing if it is not there yet.
  using Sheets = std::function<std::shared_ptr<const std::vector<uint32_t>>(int)>;
  void sheets(Sheets from) { sheetsFrom_ = std::move(from); }
  /// The same, with those of Ark and of the others.
  void guises(Sheets from) { guisesFrom_ = std::move(from); }
  /// Those of the introduction: each of its own size, [w] x [h], or nothing if it is not there yet.
  using Arts = std::function<std::shared_ptr<const Over>(int)>;
  void arts(Arts from) { artsFrom_ = std::move(from); }

  /// Whether there is anything to see between the picture before and the last one.
  bool moves() const { return moment_.moves; }

  /// The last picture, or, [part] of the way from the one before to it (0-1), onto [target], which is [outW] x [outH] and
  /// keeps the first line at 0. [even]: at the speed of the last two pictures, half of one later. The game walks 1, 2, 1, 2
  /// points, and when it is the whole place that moves, it trembles.
  void draw(float part, bool even, bool light, double seconds, GLuint target, unsigned outW, unsigned outH) {
    left_ = moment_.moves ? 1 - std::min(std::max(part, 0.f), 1.f) : 0;
    even_ = even && moment_.moves;
    picture(light, seconds, target, outW, outH);
    if (state_ > 0 && w_ && moment_.reel) reel(*moment_.reel, target, outW, outH);
    if (state_ > 0 && w_ && moment_.board) marks(moment_.board, 3, target, outW, outH);
    if (state_ > 0 && w_ && moment_.marks) marks(moment_.marks, 0, target, outW, outH);
    if (state_ > 0 && w_ && moment_.title) marks(moment_.title, 1, target, outW, outH);
    if (state_ > 0 && w_ && !moment_.hits.empty()) hits(target, outW, outH);
    said(target, outW, outH);
    if (state_ > 0 && w_ && moment_.quill) marks(moment_.quill, 2, target, outW, outH);
  }

  void release() {
    if (state_ == 0) return;
    for (GLuint& p : program_) if (p) glDeleteProgram(p), p = 0;
    for (GLuint& p : layerProgram_) if (p) glDeleteProgram(p), p = 0;
    for (Target* t : all()) drop(*t);
    keep(nullptr);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (numbers_) glDeleteBuffers(1, &numbers_);
    vao_ = numbers_ = 0;
    w_ = h_ = times_ = 0;
    said_ = Words();
    marksAre_[0] = marksAre_[1] = marksAre_[2] = marksAre_[3] = hitsAre_[0] = hitsAre_[1] = nullptr;
    sheetIs_ = 0;
    std::fill(guiseIs_, guiseIs_ + kGuises, false);
    state_ = 0;
  }

 private:
  float left_ = 0;     // how much of the way is still to go, 1 to 0
  bool even_ = false;  // as in [draw]

  /// How far back is now what goes [v] in this picture and went [was] in the one before, in points.
  float back(float v, float was) const { return v * left_ + (even_ ? (was * left_ + v * (1 - left_)) * .5f : 0); }

  void said(GLuint target, unsigned outW, unsigned outH) {
    const Words& s = moment_.words;
    if (state_ < 1 || !w_ || !s.w) return;
    const GLuint p = program_[kSaidAt];
    glBindFramebuffer(GL_FRAMEBUFFER, target);
    const float wide = s.wide * outW, high = s.high * outH;
    glViewport((GLint)(s.x * outW + .5f), (GLint)(s.y * outH + .5f), (GLsizei)(wide + .5f), (GLsizei)(high + .5f));
    glUseProgram(p);
    // With the letters of the game, as the game has them; with others, the window is drawn as fine as they are.
    bind(0, s.over ? saidDrawn_.tex[0] : saidSource_.tex[0], p, "drawn");
    glUniform1f(where(p, "bare"), s.over ? 0 : 1);
    glUniform2f(where(p, "area"), wide, high);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    triangle();
    if (s.over) {
      const GLuint q = program_[kOverAt];
      glUseProgram(q);
      bind(0, saidOver_.tex[0], q, "drawn");
      glUniform2f(where(q, "area"), wide, high);
      glUniform4f(where(q, "part"), 0, 0, 1, 1);
      triangle();
    }
    glDisable(GL_BLEND);
  }

  void picture(bool light, double seconds, GLuint target, unsigned outW, unsigned outH) {
    if (!ready() || !w_) return;
    begin();
    const Moment& m = moment_;
    const Target* see = &drawn_;
    float gone[2][2];
    for (int b = 0; b < 2; ++b) for (int c = 0; c < 2; ++c) gone[b][c] = back(m.ground[b][c], m.groundWas[b][c]);
    const Haze* const veil = m.haze && times_ == 1 && m.haze->points.size() == (size_t)w_ * h_ ? m.haze.get() : nullptr;
    const bool goes = left_ > 0 || even_, between = goes || veil;
    way(goes);
    if (between) {
      const GLuint p = program_[kBetweenAt];
      use(p, between_);
      bind(0, drawn_.tex[0], p, "now");
      bind(1, before_.tex[0], p, "before");
      bind(2, flow_.tex[0], p, "flow");
      bind(3, haze_.tex[0], p, "haze");
      glUniform1i(where(p, "walked"), m.floor);
      if (veil) glUniform3f(where(p, "veil"), veil->off[0] - back(veil->v[0], veil->w0[0]) - gone[m.floor][0], veil->off[1] - back(veil->v[1], veil->w0[1]) - gone[m.floor][1], veil->less ? -1.f : 1.f);
      else glUniform3f(where(p, "veil"), 0, 0, 0);
      glUniform4f(where(p, "ground"), gone[0][0] * 4, gone[0][1] * 4, gone[1][0] * 4, gone[1][1] * 4);
      glUniform4f(where(p, "rest"), (m.ground[0][0] - gone[0][0]) * 4, (m.ground[0][1] - gone[0][1]) * 4, (m.ground[1][0] - gone[1][0]) * 4, (m.ground[1][1] - gone[1][1]) * 4);
      triangle();
      see = &between_;
    }
    const auto falls = [&](GLuint p) {
      float is[32] = {};
      const int n = std::min<int>(m.falls.size(), 8);
      for (int i = 0; i < n; ++i) is[i * 4] = m.falls[i].x - back(m.falls[i].vx, m.falls[i].wx), is[i * 4 + 1] = m.falls[i].y - back(m.falls[i].vy, m.falls[i].wy), is[i * 4 + 2] = m.falls[i].wide;
      glUniform1i(where(p, "fallen"), n);
      glUniform4fv(where(p, "falls"), 8, is);
    };
    Target out;
    out.fbo = target;
    out.w = outW;
    out.h = outH;
    if (!light || m.flat) {
      const GLuint p = program_[kPlainAt];
      use(p, out);
      bind(0, see->tex[0], p, "drawn");
      glUniform2f(where(p, "area"), outW, outH);
      glUniform2f(where(p, "size"), (float)w_ / times_, (float)h_ / times_);
      falls(p);
      triangle();
      return;
    }
    const float day = scene_.day, open = scene_.open * scene_.day;
    const auto common = [&](GLuint p) {
      glUniform1f(where(p, "day"), day);
      glUniform1f(where(p, "open"), open);
      glUniform1f(where(p, "time"), (float)(seconds - (long)(seconds / 3600) * 3600.));
      glUniform2f(where(p, "size"), scene_.width, scene_.height);
      glUniform2f(where(p, "scroll"), m.scrollX - gone[m.floor][0], m.scrollY - gone[m.floor][1]);
    };
    float at[Scene::kLamps * 4] = {}, is[Scene::kLamps * 4] = {}, in[Scene::kWindows * 4] = {};
    const float bx = gone[m.floor][0], by = gone[m.floor][1];  // they are of the last picture
    for (size_t i = 0; i < scene_.lamps.size(); ++i) {
      const Scene::Lamp& l = scene_.lamps[i];
      const float a[4] = {l.x + bx, l.y + by, l.much, l.flame ? 1.f : 0.f}, c[4] = {l.r * l.r, l.g * l.g, l.b * l.b, 0};
      std::copy(a, a + 4, at + i * 4);
      std::copy(c, c + 4, is + i * 4);
    }
    for (size_t i = 0; i < scene_.windows.size(); ++i) {
      const Scene::Window& l = scene_.windows[i];
      const float a[4] = {l.left + bx, l.right + bx, l.sill + by, l.much};
      std::copy(a, a + 4, in + i * 4);
    }
    {
      const GLuint p = program_[kPoolsAt];
      use(p, pools_);
      bind(0, shade_.tex[0], p, "shade");
      bind(1, flow_.tex[0], p, "flow");
      common(p);
      glUniform1i(where(p, "lamps"), (GLint)scene_.lamps.size());
      glUniform4fv(where(p, "lampAt"), Scene::kLamps, at);
      glUniform4fv(where(p, "lampIs"), Scene::kLamps, is);
      triangle();
    }
    {
      const GLuint p = program_[kLitAt];
      use(p, lit_);
      bind(0, see->tex[0], p, "drawn");
      bind(1, shade_.tex[0], p, "shade");
      bind(2, glowNear_.tex[0], p, "near");
      bind(3, glowWide_.tex[0], p, "wide");
      bind(4, flow_.tex[0], p, "flow");
      bind(5, mask_.tex[0], p, "mask");
      bind(6, pools_.tex[0], p, "pools");
      common(p);
      glUniform2f(where(p, "hero"), m.heroX, m.heroY);
      falls(p);
      glUniform1i(where(p, "lamps"), (GLint)scene_.lamps.size());
      glUniform1i(where(p, "windows"), (GLint)scene_.windows.size());
      glUniform4fv(where(p, "windowAt"), Scene::kWindows, in);
      triangle();
    }
    pass(less_[0], kLessAt, {&lit_});
    pass(less_[1], kLessAt, {&less_[0]});
    softly(less_[1], softer_, softerB_, 1.2f);
    use(program_[kRunsAt], run_[0]);
    bind(0, softer_.tex[0], program_[kRunsAt], "from");
    bind(1, glowNear_.tex[0], program_[kRunsAt], "near");
    triangle();
    pass(run_[1], kLessAt, {&run_[0]});
    pass(run_[2], kLessAt, {&run_[1]});
    softly(run_[0], bloom_, bloomB_, 1.2f);
    softly(run_[2], wide_, wideB_, 1.6f);
    {
      const GLuint p = program_[kEndAt];
      use(p, out);
      bind(0, lit_.tex[0], p, "lit");
      bind(1, see->tex[0], p, "drawn");
      bind(3, softer_.tex[0], p, "softer");
      bind(4, bloom_.tex[0], p, "run");
      bind(5, wide_.tex[0], p, "runs");
      common(p);
      glUniform2f(where(p, "area"), outW, outH);
      triangle();
    }
    moment_.cut = false;
  }

  enum { kTwiceAt, kDrawnAt, kBetweenAt, kAsItIsAt, kGlowingAt, kLessAt, kSoftAt, kPoolsAt, kLitAt, kRunsAt, kEndAt, kPlainAt, kSaidAt, kOverAt, kDressedAt, kGuiseAt, kPlateAt, kPrograms };
  static constexpr const char* kInputs[4] = {"f0", "f1", "f2", "f3"};

  struct Target {
    GLuint fbo = 0;
    GLuint tex[4] = {};
    unsigned w = 0, h = 0;
  };

  std::vector<Target*> all() {
    std::vector<Target*> most = {&source_, &twice_[0], &twice_[1], &layer_[0], &layer_[1], &drawn_, &before_, &between_, &flow_, &mask_, &shade_, &shadeB_, &pools_, &glow_[0], &glow_[1], &glow_[2], &glow_[3],
            &glowNear_, &glowNearB_, &glowWide_, &glowWideB_, &lit_, &less_[0], &less_[1], &softer_, &softerB_, &run_[0], &run_[1], &run_[2],
            &bloom_, &bloomB_, &wide_, &wideB_, &saidSource_, &saidTwice_[0], &saidTwice_[1], &saidLayer_[0], &saidLayer_[1], &saidDrawn_, &saidOver_,
            &dressed_, &cells_, &more_, &haze_, &sheet_,
            &grid_, &wave_, &marks_[0], &marks_[1], &marks_[2], &marks_[3], &hits_[0], &hits_[1]};
    for (Target& t : guise_) most.push_back(&t);
    for (Target& t : seen_) most.push_back(&t);
    for (Target& t : how_) most.push_back(&t);
    return most;
  }

  /// Four times as big: twice by its neighbours, and the network over that.
  void enlarge(const Target& from, Target* twice, Target* layer, const Target& to) {
    pass(twice[0], kTwiceAt, {&from});
    pass(twice[1], kTwiceAt, {&twice[0]});
    for (int l = 0; l < kNetLayers; ++l) {
      use(layerProgram_[l], layer[l & 1]);
      if (l) for (int i = 0; i < 4; ++i) bind(i, layer[~l & 1].tex[i], layerProgram_[l], kInputs[i]);
      else bind(0, twice[1].tex[0], layerProgram_[0], kInputs[0]);
      triangle();
    }
    use(program_[kDrawnAt], to);
    for (int i = 0; i < 4; ++i) bind(i, layer[(kNetLayers - 1) & 1].tex[i], program_[kDrawnAt], kInputs[i]);
    bind(4, twice[1].tex[0], program_[kDrawnAt], "big");
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, numbers_);
    triangle();
  }

  void dress(const Dress& d) {
    if (!sheetsFrom_ || d.cells.size() != (size_t)w_ * h_) return;
    if (sheetIs_ != d.sheet) {
      const auto points = sheetsFrom_(d.sheet);
      if (!points || points->size() != 2048 * 2048) return;
      if (!sheet_.fbo) make(sheet_, 2048, 2048, false, false);
      load(sheet_, 2048, 2048, points->data());
      sheetIs_ = d.sheet;
    }
    load(cells_, w_, h_, d.cells.data());
    load(more_, w_, h_, d.more.data());
    const GLuint p = program_[kDressedAt];
    use(p, dressed_);
    bind(0, drawn_.tex[0], p, "drawn");
    bind(1, twice_[1].tex[0], p, "big");
    bind(2, cells_.tex[0], p, "cells");
    bind(3, more_.tex[0], p, "more");
    bind(4, sheet_.tex[0], p, "blocks");
    glUniform3f(where(p, "gain"), d.gain[0], d.gain[1], d.gain[2]);
    glUniform3f(where(p, "less"), d.less[0] / 255, d.less[1] / 255, d.less[2] / 255);
    glUniform1f(where(p, "ran"), d.ran);
    triangle();
    std::swap(drawn_, dressed_);
  }

  void marks(const std::shared_ptr<const Over>& is, int which, GLuint target, unsigned outW, unsigned outH) {
    const Over& o = *is;
    if (o.w < 1 || o.h < 1) return;
    Target& t = marks_[which];
    if (is != marksAre_[which]) {
      if (t.w != o.w * 4u || t.h != o.h * 4u) make(t, o.w * 4, o.h * 4, false, true);
      load(t, o.w * 4, o.h * 4, o.points.data());
      marksAre_[which] = is;
    }
    const float kx = (float)outW * times_ / w_, ky = (float)outH * times_ / h_;
    const GLuint p = program_[kOverAt];
    glBindFramebuffer(GL_FRAMEBUFFER, target);
    glViewport((GLint)std::lround(o.x * kx), (GLint)std::lround(o.y * ky), (GLsizei)std::lround(o.w * kx), (GLsizei)std::lround(o.h * ky));
    glUseProgram(p);
    bind(0, t.tex[0], p, "drawn");
    glUniform2f(where(p, "area"), o.w * kx, o.h * ky);
    glUniform4f(where(p, "part"), 0, 0, 1, 1);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    triangle();
    glDisable(GL_BLEND);
  }

  /// Only the pictures of this scene are kept.
  void keep(const Reel* r) {
    for (int i = 0; i < kArts; ++i) {
      if (!art_[i] || (r && std::any_of(r->plates.begin(), r->plates.end(), [&](const Plate& p) { return p.art == i; }))) continue;
      glDeleteTextures(1, &art_[i]);
      art_[i] = 0;
    }
  }

  void reel(const Reel& r, GLuint target, unsigned outW, unsigned outH) {
    keep(&r);
    const float kx = (float)outW * times_ / w_, ky = (float)outH * times_ / h_;
    const GLint left = (GLint)std::lround(r.left * kx), wide = (GLint)std::lround(256 * kx), high = (GLint)std::lround(224 * ky);
    if (r.grid.size() == Reel::kAcross * Reel::kDown) {
      if (!grid_.fbo) make(grid_, Reel::kAcross, Reel::kDown, false, true);
      load(grid_, Reel::kAcross, Reel::kDown, r.grid.data());
    }
    if (r.wave.size() == 224) {
      if (!wave_.fbo) make(wave_, 1, 224, false, true);
      load(wave_, 1, 224, r.wave.data());
    }
    const GLuint p = program_[kPlateAt];
    for (const Plate& a : r.plates) {
      if (a.art < 0 || a.art >= kArts) continue;
      if (!art_[a.art]) {
        const auto is = artsFrom_ ? artsFrom_(a.art) : nullptr;
        if (!is || is->w < 1 || is->points.size() != (size_t)is->w * is->h) continue;
        glActiveTexture(GL_TEXTURE0);
        glGenTextures(1, &art_[a.art]);
        glBindTexture(GL_TEXTURE_2D, art_[a.art]);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, is->w, is->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, is->points.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      }
      glBindFramebuffer(GL_FRAMEBUFFER, target);
      glViewport(left, 0, wide, high);
      // Turned, it does not go beyond the circle round its pivot.
      float x0 = a.x, y0 = a.y, x1 = a.x + a.w, y1 = a.y + a.h;
      if (a.turn) {
        float most = 0;
        for (int k = 0; k < 4; ++k) most = std::max(most, std::hypot((k & 1 ? x1 : x0) - a.about[0], (k & 2 ? y1 : y0) - a.about[1]));
        x0 = a.about[0] - most, x1 = a.about[0] + most, y0 = a.about[1] - most, y1 = a.about[1] + most;
      }
      const float squeeze = a.round ? kx / ky : 1;
      if (a.round) x0 = a.about[0] + (x0 - a.about[0]) / squeeze, x1 = a.about[0] + (x1 - a.about[0]) / squeeze;
      const GLint l = std::max((GLint)std::floor(x0 * kx), 0), t = std::max((GLint)std::floor(y0 * ky), 0), rr = std::min((GLint)std::ceil(x1 * kx), wide), b = std::min((GLint)std::ceil(y1 * ky), high);
      if (l >= rr || t >= b) continue;
      glEnable(GL_SCISSOR_TEST);
      glScissor(left + l, t, rr - l, b - t);
      glUseProgram(p);
      bind(0, art_[a.art], p, "art");
      bind(1, grid_.tex[0], p, "grid");
      bind(2, wave_.tex[0], p, "wave");
      glUniform4f(where(p, "box"), a.x, a.y, a.w, a.h);
      glUniform4f(where(p, "part"), a.part[0], a.part[1], a.part[2], a.part[3]);
      glUniform3f(where(p, "about"), a.about[0], a.about[1], a.turn * 3.14159265f / 180);
      glUniform1f(where(p, "squeeze"), squeeze);
      glUniform3f(where(p, "gain"), a.gain[0], a.gain[1], a.gain[2]);
      glUniform3f(where(p, "less"), a.less[0], a.less[1], a.less[2]);
      glUniform2f(where(p, "how"), a.grid && grid_.fbo ? 1 : 0, a.wave && wave_.fbo ? 1 : 0);
      glUniform1f(where(p, "much"), a.much);
      glUniform1f(where(p, "adds"), a.adds);
      glEnable(GL_BLEND);
      glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
      triangle();
      glDisable(GL_BLEND);
      glDisable(GL_SCISSOR_TEST);
    }
  }

  void hits(GLuint target, unsigned outW, unsigned outH) {
    const float kx = (float)outW * times_ / w_, ky = (float)outH * times_ / h_;
    const GLuint p = program_[kOverAt];
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    for (const Hit& h : moment_.hits) {
      int n = 0;  // two colours at once: who hits and who is hit
      while (n < 2 && hitsAre_[n] != h.ten) ++n;
      if (n == 2) {
        n = hitsNext_ ^= 1;
        if (hits_[n].w != h.ten->w * 4u || hits_[n].h != h.ten->h * 4u) make(hits_[n], h.ten->w * 4, h.ten->h * 4, false, true);
        load(hits_[n], h.ten->w * 4, h.ten->h * 4, h.ten->points.data());
        hitsAre_[n] = h.ten;
      }
      glBindFramebuffer(GL_FRAMEBUFFER, target);
      const float across = (float)h.ten->w / h.many, down = (float)h.ten->h;
      glViewport((GLint)std::lround((h.x - h.left - back(h.vx, h.wx)) * kx), (GLint)std::lround((h.y - h.top - back(h.vy, h.wy)) * ky), (GLsizei)std::lround(across * kx), (GLsizei)std::lround(down * ky));
      glUseProgram(p);
      bind(0, hits_[n].tex[0], p, "drawn");
      glUniform2f(where(p, "area"), across * kx, down * ky);
      glUniform4f(where(p, "part"), (float)h.what / h.many, 0, 1.f / h.many, 1);
      triangle();
    }
    glDisable(GL_BLEND);
  }

  // Each one is drawn apart, and only the piece where he is goes back to the picture: there may be a whole village.
  void guises(const std::vector<std::shared_ptr<const Guise>>& all) {
    glEnable(GL_SCISSOR_TEST);
    int n = 0;
    for (const auto& g : all) if (g && n < kDressers) guise(*g, n++);
    glDisable(GL_SCISSOR_TEST);
  }

  void guise(const Guise& g, int n) {
    if (g.sheet < 0 || g.sheet >= kGuises || g.columns < 1 || g.rows < 1) return;
    Target& t = guise_[g.sheet];
    if (!guiseIs_[g.sheet]) {
      const auto points = guisesFrom_ ? guisesFrom_(g.sheet) : nullptr;
      if (!points || points->size() != 2048 * 2048) return missing.fails(g.sheet);
      while (glGetError() != GL_NO_ERROR) {}
      make(t, 2048, 2048, false, false);
      load(t, 2048, 2048, points->data());
      if (glGetError() != GL_NO_ERROR) return drop(t), missing.fails(g.sheet);  // no room for it
      guiseIs_[g.sheet] = true;
    }
    const int left = std::max(g.x, 0), top = std::max(g.y, 0), right = std::min(g.x + g.w, (int)drawn_.w), bottom = std::min(g.y + g.h, (int)drawn_.h);
    if (left >= right || top >= bottom) return;
    Target &seen = seen_[n], &how = how_[n];
    if (seen.w < (unsigned)g.columns || seen.h < (unsigned)g.rows) {
      const unsigned w = std::max(seen.w, (g.columns + 31u) & ~31u), h = std::max(seen.h, (g.rows + 31u) & ~31u);
      make(seen, w, h, false, true), make(how, w, h, false, true);
    }
    load(seen, g.columns, g.rows, g.seen.data());
    load(how, g.columns, g.rows, g.how.data());
    const GLuint p = program_[kGuiseAt];
    use(p, dressed_);
    glScissor(left, top, right - left, bottom - top);
    bind(0, drawn_.tex[0], p, "drawn");
    bind(1, t.tex[0], p, "sheet");
    bind(2, seen.tex[0], p, "seen");
    bind(3, how.tex[0], p, "how");
    glUniform4i(where(p, "place"), g.x, g.y, g.w, g.h);
    glUniform2i(where(p, "from"), g.from[0], g.from[1]);
    glUniform4f(where(p, "box"), g.left, g.top, g.columns, g.rows);
    glUniform1i(where(p, "mirrored"), g.mirrored);
    glUniform3f(where(p, "gain"), g.gain[0], g.gain[1], g.gain[2]);
    glUniform3f(where(p, "add"), g.add[0], g.add[1], g.add[2]);
    glUniform1f(where(p, "sign"), g.less ? -1.f : 1.f);
    glUniform1i(where(p, "other"), g.other);
    glUniform1i(where(p, "armed"), g.armed);
    if (g.armed) glUniform3fv(where(p, "arm"), 8, g.arm);
    if (g.other) glUniform3fv(where(p, "painted"), 15, g.painted), glUniform3fv(where(p, "wears"), 15, g.wears);
    triangle();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, dressed_.fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawn_.fbo);
    glBlitFramebuffer(left, top, right, bottom, left, top, right, bottom, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  }

  // The words change only now and then: a letter more, another page.
  void take(const Words& s) {
    if (!s.w || s == said_) return;
    if (s.w != said_.w || s.h != said_.h) {
      make(saidSource_, s.w, s.h, false, false);
      make(saidTwice_[0], s.w * 2, s.h * 2, false, false);
      make(saidTwice_[1], s.w * 4, s.h * 4, false, false);
      for (Target& l : saidLayer_) make(l, s.w, s.h, true, false, 4);
      make(saidDrawn_, s.w * 4, s.h * 4, false, true);
    }
    if (s.over && s.over != said_.over) {
      if (saidOver_.w != s.w * 4 || saidOver_.h != s.h * 4) make(saidOver_, s.w * 4, s.h * 4, false, true);
      load(saidOver_, s.w * 4, s.h * 4, s.over->data());
    }
    if (s.w == said_.w && s.h == said_.h && s.points == said_.points) {
      said_.over = s.over;
      return;
    }
    said_ = s;
    load(saidSource_, s.w, s.h, s.points.data());
    enlarge(saidSource_, saidTwice_, saidLayer_, saidDrawn_);
  }

  static void drop(Target& t) {
    if (t.fbo) glDeleteFramebuffers(1, &t.fbo);
    for (GLuint& x : t.tex) if (x) glDeleteTextures(1, &x);
    t = Target();
  }

  /// [half]: 16 bits floating; the light goes over 1.
  static void make(Target& t, unsigned w, unsigned h, bool half, bool smooth, int textures = 1) {
    drop(t);
    t.w = w ? w : 1;
    t.h = h ? h : 1;
    glGenFramebuffers(1, &t.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
    glGenTextures(textures, t.tex);
    GLenum at[4] = {};
    for (int i = 0; i < textures; ++i) {
      glBindTexture(GL_TEXTURE_2D, t.tex[i]);
      glTexImage2D(GL_TEXTURE_2D, 0, half ? GL_RGBA16F : GL_RGBA8, t.w, t.h, 0, GL_RGBA, half ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE, nullptr);
      const GLint how = smooth ? GL_LINEAR : GL_NEAREST;
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, how);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, how);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      at[i] = GL_COLOR_ATTACHMENT0 + i;
      glFramebufferTexture2D(GL_FRAMEBUFFER, at[i], GL_TEXTURE_2D, t.tex[i], 0);
    }
    glDrawBuffers(textures, at);
  }

  void size(unsigned w, unsigned h, unsigned t) {
    w_ = w, h_ = h, times_ = t;
    const unsigned cw = std::min<unsigned>(w / t, Scene::kMostW), ch = std::min<unsigned>(h / t, Scene::kMostH), k = t == 1 ? 4 : 1;
    make(source_, w, h, false, false);
    if (t == 1) {
      make(twice_[0], w * 2, h * 2, false, false);
      make(twice_[1], w * 4, h * 4, false, false);
      for (Target& l : layer_) make(l, w, h, true, false, 4);
      make(dressed_, w * 4, h * 4, false, true);
      make(cells_, w, h, false, false);
      make(more_, w, h, false, true);
      make(haze_, w, h, false, true);
    }
    make(drawn_, w * k, h * k, false, true);
    make(before_, w * k, h * k, false, true);
    make(between_, w * k, h * k, false, true);
    make(flow_, cw, ch, false, true);
    wayDone_ = -1;
    make(mask_, cw, ch, false, true);
    make(shade_, cw, ch, false, true);
    make(shadeB_, cw, ch, false, true);
    make(pools_, cw, ch, true, true);
    for (int i = 0; i < 4; ++i) make(glow_[i], cw >> (i + 1), ch >> (i + 1), true, true);
    make(glowNear_, cw >> 2, ch >> 2, true, true);
    make(glowNearB_, cw >> 2, ch >> 2, true, true);
    make(glowWide_, cw >> 4, ch >> 4, true, true);
    make(glowWideB_, cw >> 4, ch >> 4, true, true);
    const unsigned W = cw * 4, H = ch * 4;
    make(lit_, W, H, true, true);
    for (int i = 0; i < 2; ++i) make(less_[i], W >> (i + 1), H >> (i + 1), true, true);
    make(softer_, W >> 2, H >> 2, true, true);
    make(softerB_, W >> 2, H >> 2, true, true);
    for (int i = 0; i < 3; ++i) make(run_[i], W >> (i + 2), H >> (i + 2), true, true);
    make(bloom_, W >> 2, H >> 2, true, true);
    make(bloomB_, W >> 2, H >> 2, true, true);
    make(wide_, W >> 4, H >> 4, true, true);
    make(wideB_, W >> 4, H >> 4, true, true);
  }

  void begin() {
    glBindVertexArray(vao_);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
  }

  // For each point of the console: how far back is the actor that is there now (0, none), and the one nearby, for its shadow.
  // In quarters of a point; 128 is not to move.
  void way(bool some) {
    const unsigned w = flow_.w, h = flow_.h;
    if (!some && !wayDone_) return;
    wayDone_ = some;
    const auto byte = [](float v) { return (uint8_t)std::min(std::max((int)std::floor(128.5f + v * 4), 1), 255); };
    const int *floor = moment_.ground[moment_.floor], *was = moment_.groundWas[moment_.floor];
    const uint8_t gx = byte(-back(floor[0], was[0])), gy = byte(-back(floor[1], was[1]));
    flowing_.assign((size_t)w * h * 4, 0);
    if (!some) std::fill(flowing_.begin(), flowing_.end(), 128);  // everybody where they are
    else for (size_t i = 0; i < flowing_.size(); i += 4) flowing_[i + 2] = gx, flowing_[i + 3] = gy;
    if (some) {
      const unsigned bw = w / 8 + 1, bh = h / 8 + 1;
      blocks_.assign((size_t)bw * bh * 2, 0);
      const int8_t* a = moment_.actors.data();
      for (unsigned y = 0; y < h; ++y) {
        for (unsigned x = 0; x < w; ++x, a += 4) {
          if (scene_.width == (int)w && !scene_.mask.empty() && !scene_.mask[((size_t)y * w + x) * 4]) continue;
          const float bx = back(a[0], a[2]), by = back(a[1], a[3]), dx = x - bx, dy = y - by;
          const uint8_t vx = byte(bx), vy = byte(by);
          uint8_t* b = &blocks_[((y / 8) * bw + x / 8) * 2];
          b[0] = vx, b[1] = vy;
          if (vx == 128 && vy == 128 && gx == 128 && gy == 128) continue;
          for (int ey = (int)std::floor(dy); ey <= (int)std::ceil(dy); ++ey) {
            for (int ex = (int)std::floor(dx); ex <= (int)std::ceil(dx); ++ex) {
              if (ex < 0 || ey < 0 || ex >= (int)w || ey >= (int)h) continue;
              uint8_t* f = &flowing_[((size_t)ey * w + ex) * 4];
              f[0] = vx, f[1] = vy;
            }
          }
        }
      }
      // Shadows fall below and to the left: up to four blocks away.
      for (unsigned y = 0; y < h; ++y) {
        for (unsigned x = 0; x < w; ++x) {
          const int by = y / 8, bx = x / 8;
          static const int kNear[][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}, {2, 0}, {1, -1}, {2, -1}, {3, -1}, {-1, -1}, {3, 0}, {0, -2}};
          for (const auto& n : kNear) {
            const int cx = bx + n[0], cy = by + n[1];
            if (cx < 0 || cy < 0 || cx >= (int)bw || cy >= (int)bh || !blocks_[(cy * bw + cx) * 2]) continue;
            uint8_t* f = &flowing_[((size_t)y * w + x) * 4];
            f[2] = blocks_[(cy * bw + cx) * 2], f[3] = blocks_[(cy * bw + cx) * 2 + 1];
            break;
          }
        }
      }
    }
    load(flow_, w, h, reinterpret_cast<const uint32_t*>(flowing_.data()));
  }

  static void load(const Target& t, unsigned w, unsigned h, const uint32_t* data) {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, t.tex[0]);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, data);
  }

  static void use(GLuint program, const Target& to) {
    glBindFramebuffer(GL_FRAMEBUFFER, to.fbo);
    glViewport(0, 0, to.w, to.h);
    glUseProgram(program);
  }

  static GLint where(GLuint program, const char* name) { return glGetUniformLocation(program, name); }

  static void bind(int unit, GLuint texture, GLuint program, const char* name) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(where(program, name), unit);
  }

  static void triangle() { glDrawArrays(GL_TRIANGLES, 0, 3); }

  void pass(const Target& to, int program, std::initializer_list<const Target*> from) {
    use(program_[program], to);
    bind(0, (*from.begin())->tex[0], program_[program], "from");
    triangle();
  }

  void softly(const Target& from, const Target& to, const Target& between, float step) {
    const GLuint p = program_[kSoftAt];
    use(p, between);
    bind(0, from.tex[0], p, "from");
    glUniform2f(where(p, "way"), step, 0);
    triangle();
    use(p, to);
    bind(0, between.tex[0], p, "from");
    glUniform2f(where(p, "way"), 0, step);
    triangle();
  }

  static GLuint compile(GLenum kind, const std::string& text) {
    const GLuint s = glCreateShader(kind);
    const char* c = text.c_str();
    glShaderSource(s, 1, &c, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (ok) return s;
    glDeleteShader(s);
    return 0;
  }

  static GLuint link(const std::string& fragment) {
    const GLuint v = compile(GL_VERTEX_SHADER, kVertex), f = compile(GL_FRAGMENT_SHADER, fragment);
    GLuint p = 0;
    if (v && f) {
      p = glCreateProgram();
      glAttachShader(p, v);
      glAttachShader(p, f);
      glLinkProgram(p);
      GLint ok = 0;
      glGetProgramiv(p, GL_LINK_STATUS, &ok);
      if (!ok) glDeleteProgram(p), p = 0;
    }
    if (v) glDeleteShader(v);
    if (f) glDeleteShader(f);
    return p;
  }

  // The numbers of the network go written in the program: a phone may not have room for so many apart.
  static std::string layer(int l, const Net& net) {
    std::string s = std::string(kHead) + "uniform sampler2D f0, f1, f2, f3;\n";
    char b[96];
    for (int o = 0; o < 4; ++o) std::snprintf(b, sizeof b, "layout(location = %d) out vec4 o%d;\n", o, o), s += b;
    s += l ? "void main() {\n  ivec2 p = ivec2(gl_FragCoord.xy), m = textureSize(f0, 0) - 1, q;\n  vec4 v;\n"
           : "void main() {\n  ivec2 p = ivec2(gl_FragCoord.xy), m = textureSize(f0, 0) / 4 - 1, q;\n  vec4 v, a, b, c, d;\n";
    for (int o = 0; o < 4; ++o) {
      std::snprintf(b, sizeof b, "  vec4 s%d = vec4(%.5f,%.5f,%.5f,%.5f);\n", o, net.bias(l, o * 4), net.bias(l, o * 4 + 1), net.bias(l, o * 4 + 2), net.bias(l, o * 4 + 3));
      s += b;
    }
    const auto times = [&](int y, int x, int k, int columns) {
      for (int o = 0; o < 4; ++o) {
        s += "  s" + std::to_string(o) + (columns == 4 ? " += mat4(" : " += v.x * vec4(");
        for (int i = 0; i < columns; ++i) for (int j = 0; j < 4; ++j) std::snprintf(b, sizeof b, "%s%.5f", i || j ? "," : "", net.weight(l, y, x, k * 4 + i, o * 4 + j)), s += b;
        s += columns == 4 ? ") * v;\n" : ");\n";
      }
    };
    for (int y = 0; y < 3; ++y) {
      for (int x = 0; x < 3; ++x) {
        std::snprintf(b, sizeof b, "  q = clamp(p + ivec2(%d, %d), ivec2(0), m);\n", x - 1, y - 1);
        s += b;
        if (l) {
          for (int k = 0; k < 4; ++k) s += "  v = texelFetch(f" + std::to_string(k) + ", q, 0);\n", times(y, x, k, 4);
          continue;
        }
        // The four corners of what Scale2x made of this point, and whether it is an actor.
        s += "  a = texelFetch(f0, q * 4, 0);\n  b = texelFetch(f0, q * 4 + ivec2(3, 0), 0);\n  c = texelFetch(f0, q * 4 + ivec2(0, 3), 0);\n  d = texelFetch(f0, q * 4 + 3, 0);\n"
             "  v = vec4(a.rgb, b.r) * 2. - .8;\n";
        times(y, x, 0, 4);
        s += "  v = vec4(b.gb, c.rg) * 2. - .8;\n";
        times(y, x, 1, 4);
        s += "  v = vec4(c.b, d.rgb) * 2. - .8;\n";
        times(y, x, 2, 4);
        s += "  { int t = int(a.a * 255. + .5) & 15; v.x = t == 5 || t == 6 ? 1. : -1.; }\n";
        times(y, x, 3, 1);
      }
    }
    return s + "  o0 = max(s0, 0.);\n  o1 = max(s1, 0.);\n  o2 = max(s2, 0.);\n  o3 = max(s3, 0.);\n}";
  }

  bool build() {
    const char* const text[kPrograms] = {kTwice, kDrawn, kBetween, kAsItIs, kGlowing, kLess, kSoft, kPools, kLit, kRuns, kEnd, kPlain, kSaid, kOverSaid, kDressed, kGuise, kPlate};
    glGenVertexArrays(1, &vao_);
    for (int i = 0; i < kPrograms; ++i) if (!(program_[i] = link(std::string(kHead) + text[i]))) return false;
    const Net net;
    for (int l = 0; l < kNetLayers; ++l) if (!(layerProgram_[l] = link(layer(l, net)))) return false;
    std::vector<float> all(816 * 4);
    for (int k = 0; k < 16; ++k) {
      for (int o = 0; o < kNetOut; ++o) {
        for (int i = 0; i < kNetWide; ++i) all[(k * 17 + i) * 12 + o] = net.last(i, k * kNetOut + o);
        all[(k * 17 + kNetWide) * 12 + o] = net.lastBias(k * kNetOut + o);
      }
    }
    glGenBuffers(1, &numbers_);
    glBindBuffer(GL_UNIFORM_BUFFER, numbers_);
    glBufferData(GL_UNIFORM_BUFFER, all.size() * sizeof(float), all.data(), GL_STATIC_DRAW);
    glUniformBlockBinding(program_[kDrawnAt], glGetUniformBlockIndex(program_[kDrawnAt], "Numbers"), 0);
    // Floating point textures to draw on are not in every GPU of OpenGL ES 3.0.
    Target t;
    make(t, 8, 8, true, true, 4);
    const bool can = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    drop(t);
    return can;
  }

  int state_ = 0;
  Moment moment_;
  std::vector<uint8_t> flowing_, blocks_;
  bool wayDone_ = true;
  GLuint vao_ = 0;
  GLuint program_[kPrograms] = {};
  GLuint layerProgram_[kNetLayers] = {};
  GLuint numbers_ = 0;
  unsigned w_ = 0, h_ = 0, times_ = 0;
  Scene scene_;
  Words said_;
  Target saidSource_, saidTwice_[2], saidLayer_[2], saidDrawn_, saidOver_;
  Target source_, twice_[2], layer_[2], drawn_, before_, between_, flow_, mask_, shade_, shadeB_, pools_, glow_[4], glowNear_, glowNearB_, glowWide_, glowWideB_;
  Target dressed_, cells_, more_, haze_, sheet_, marks_[4], hits_[2];
  static constexpr int kGuises = 20, kDressers = 64;  // sheets, and who can be seen at once
  Target guise_[kGuises], seen_[kDressers], how_[kDressers];
  std::shared_ptr<const Over> hitsAre_[2];
  int hitsNext_ = 0;
  std::shared_ptr<const Over> marksAre_[4];
  int sheetIs_ = 0;
  bool guiseIs_[kGuises] = {};
  std::vector<uint32_t> withHim_;
  std::vector<uint8_t> whose_;  // for each point, 1 + which of [people_] is there
  std::vector<Scene::Box> people_;
  Sheets sheetsFrom_, guisesFrom_;
  Arts artsFrom_;
  static constexpr int kArts = 16;
  GLuint art_[kArts] = {};
  Target grid_, wave_;
  Target lit_, less_[2], softer_, softerB_, run_[3], bloom_, bloomB_, wide_, wideB_;
};

}  // namespace ark_light
