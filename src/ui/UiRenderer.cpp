#include "ui/UiRenderer.h"

namespace fy {

namespace {

const char* const kVertex = R"glsl(
layout(location = 0) in vec4 iRect;    // 像素
layout(location = 1) in vec4 iUv;
layout(location = 2) in vec4 iTop;
layout(location = 3) in vec4 iBottom;
layout(location = 4) in vec4 iParams;  // 種類、參數 a b c
layout(location = 5) in vec4 iClip;
uniform vec2 uScreen;
out vec2 vLocal;    // 相對矩形中心
out vec2 vUv;
out vec2 vPixel;
flat out vec2 vHalf;
flat out vec4 vTop, vBottom, vParams, vClip;
void main() {
  vec2 k = vec2(gl_VertexID & 1, gl_VertexID >> 1);
  int kind = int(iParams.x);
  float grow = kind == 2 ? iParams.y * 2. : kind < 4 ? 1. : 0.;  // 反鋸齒與外暈需要的額外範圍
  vec2 p = mix(iRect.xy - grow, iRect.xy + iRect.zw + grow, k);
  vHalf = iRect.zw * .5;
  vLocal = p - iRect.xy - vHalf;
  vUv = mix(iUv.xy, iUv.zw, k);
  vPixel = p;
  vTop = iTop;
  vBottom = iBottom;
  vParams = iParams;
  vClip = iClip;
  gl_Position = vec4(p.x / uScreen.x * 2. - 1., 1. - p.y / uScreen.y * 2., 0., 1.);
}
)glsl";

const char* const kFragment = R"glsl(
uniform sampler2D uFont;
uniform sampler2D uIcons;
uniform sampler2D uA;
in vec2 vLocal;
in vec2 vUv;
in vec2 vPixel;
flat in vec2 vHalf;
flat in vec4 vTop, vBottom, vParams, vClip;
out vec4 o;

// 缺角矩形：四個角各少一小塊，呼應方塊世界的造型
float notched(vec2 p, vec2 h, float c) {
  vec2 q = abs(p);
  vec2 a = q - vec2(h.x - c, h.y), b = q - vec2(h.x, h.y - c);
  return min(max(a.x, a.y), max(b.x, b.y));
}

void main() {
  if (vPixel.x < vClip.x || vPixel.y < vClip.y || vPixel.x > vClip.z || vPixel.y > vClip.w) discard;
  int kind = int(vParams.x);
  vec2 along = clamp(vLocal / max(vHalf * 2., 1.) + .5, 0., 1.);
  vec4 c = mix(vTop, vBottom, kind == 0 && vParams.z > .5 ? along.x : along.y);
  if (kind == 0) {
    c.a *= clamp(.5 - notched(vLocal, vHalf, vParams.y), 0., 1.);
  } else if (kind == 1) {
    float d = notched(vLocal, vHalf, vParams.y), t = vParams.z;
    vec2 inner = vHalf - t;
    c.a *= clamp(.5 - d, 0., 1.) * clamp(.5 + notched(vLocal, inner, vParams.y), 0., 1.);
  } else if (kind == 2) {
    vec2 q = max(abs(vLocal) - vHalf + vParams.y, 0.);
    float k = clamp(1. - length(q) / (vParams.y * 2.), 0., 1.);
    c.a *= k * k * (3. - 2. * k);
  } else if (kind == 3) {
    float d = abs(length(vLocal) - vHalf.x + vParams.y * .5) - vParams.y * .5;
    float turn = fract(atan(vLocal.x, -vLocal.y) / 6.2831853 - vParams.z + 1.);
    c.a *= clamp(.5 - d, 0., 1.) * (turn <= vParams.w ? 1. : 0.);
  } else if (kind == 4) {
    c.a *= texture(uFont, vUv).r;
  } else {
    vec4 t = kind == 5 ? texture(uIcons, vUv) : vec4(texture(uA, vUv).rgb, 1.);
    t.rgb = mix(t.rgb, vec3(dot(t.rgb, vec3(.3, .59, .11))) * .8, vParams.y);
    o = t * vec4(c.rgb, 1.) * c.a;  // 圖示已經乘過透明度
    return;
  }
  o = vec4(c.rgb * c.a, c.a);
}
)glsl";

}  // namespace

UiRenderer::UiRenderer(Font& font, const IconAtlas& icons) : font_(font), icons_(icons), program_("介面", kVertex, kFragment), array_(GlVertexArray::make()), buffer_(GlBuffer::make()) {
  glBindVertexArray(array_.id());
  glBindBuffer(GL_ARRAY_BUFFER, buffer_.id());
  for (GLuint i = 0; i < 6; i++) {
    glEnableVertexAttribArray(i);
    glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, sizeof(Shape), reinterpret_cast<void*>(std::size_t{i} * 16));
    glVertexAttribDivisor(i, 1);
  }
  glBindVertexArray(0);
}

void UiRenderer::begin(const Window& window, double userScale) {
  pixels_ = window.pixels();
  framebuffer_ = window.framebuffer();
  // 以 1280×760 為設計基準，視窗越大介面越大
  const double fit = std::min(pixels_.width / 1280.0, pixels_.height / 760.0);
  scale_ = std::max(.4, fit * userScale);
  width_ = pixels_.width / scale_;
  height_ = pixels_.height / scale_;
  shapes_.clear();
  clips_ = {screen()};
  alphas_ = {1};
  font_.beginFrame();
}

void UiRenderer::end() { flush(); }

void UiRenderer::flush() {
  if (shapes_.empty()) return;
  glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
  glViewport(0, 0, pixels_.width, pixels_.height);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glActiveTexture(GL_TEXTURE5);
  glBindTexture(GL_TEXTURE_2D, font_.texture());
  glActiveTexture(GL_TEXTURE6);
  glBindTexture(GL_TEXTURE_2D, icons_.texture());
  program_.use();
  glUniform2f(program_.uniform("uScreen"), float(pixels_.width), float(pixels_.height));
  glBindVertexArray(array_.id());
  glBindBuffer(GL_ARRAY_BUFFER, buffer_.id());
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(shapes_.size() * sizeof(Shape)), shapes_.data(), GL_STREAM_DRAW);
  glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(shapes_.size()));
  glBindVertexArray(0);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  shapes_.clear();
}

UiRenderer::Shape& UiRenderer::push(Kind kind, const Rect& r, const Color& top, const Color& bottom, double a, double b, double c) {
  const auto k = scale_, alpha = alphas_.back();
  const Rect& clip = clips_.back();
  Shape& s = shapes_.emplace_back();
  s = {{float(r.x * k), float(r.y * k), float(r.w * k), float(r.h * k)},
       {0, 0, 1, 1},
       {float(top.r), float(top.g), float(top.b), float(top.a * alpha)},
       {float(bottom.r), float(bottom.g), float(bottom.b), float(bottom.a * alpha)},
       {float(static_cast<int>(kind)), float(a), float(b), float(c)},
       {float(clip.x * k), float(clip.y * k), float(clip.right() * k), float(clip.bottom() * k)}};
  return s;
}

void UiRenderer::gradient(const Rect& r, const Color& top, const Color& bottom, double corner) { push(Kind::Fill, r, top, bottom, corner * scale_); }

void UiRenderer::fade(const Rect& r, const Color& left, const Color& right) { push(Kind::Fill, r, left, right, 0, 1); }

void UiRenderer::border(const Rect& r, const Color& c, double thickness, double corner) { push(Kind::Border, r, c, c, corner * scale_, std::max(1.0, std::round(thickness * scale_))); }

void UiRenderer::glow(const Rect& r, const Color& c, double spread) { push(Kind::Glow, r, c, c, spread * scale_); }

void UiRenderer::ring(double cx, double cy, double radius, double thickness, const Color& c, double from, double portion) { push(Kind::Ring, Rect::centered(cx, cy, radius * 2, radius * 2), c, c, thickness * scale_, from, portion); }

void UiRenderer::line(double x0, double y0, double x1, double y1, const Color& c, double thickness) {
  const double t = std::max(1.0, std::round(thickness * scale_)) / scale_;
  if (y0 == y1) push(Kind::Fill, {std::min(x0, x1), std::round(y0 * scale_) / scale_ - t / 2, std::abs(x1 - x0), t}, c, c);
  else push(Kind::Fill, {std::round(x0 * scale_) / scale_ - t / 2, std::min(y0, y1), t, std::abs(y1 - y0)}, c, c);
}

void UiRenderer::text(const std::string& s, double x, double y, const TextStyle& style) {
  if (s.empty()) return;
  const double px = std::max(6.0, std::round(style.size * scale_)), spacing = style.spacing * scale_;
  const Font::Line& line = font_.layout(s, px, style.weight, spacing);
  double left = x * scale_;
  if (style.align == Align::Center) left -= line.width / 2;
  if (style.align == Align::Right) left -= line.width;
  // 中文字身的中心約在基線上方 0.38 字高
  const float ox = std::round(float(left)), oy = std::round(float(y * scale_ + px * .38));
  auto emit = [&](float dx, float dy, const Color& c) {
    for (const Font::Quad& q : line.quads) {
      Shape& g = push(Kind::Glyph, {}, c, c);
      g.rect[0] = ox + q.x + dx;
      g.rect[1] = oy + q.y + dy;
      g.rect[2] = q.w;
      g.rect[3] = q.h;
      g.uv[0] = q.u0;
      g.uv[1] = q.v0;
      g.uv[2] = q.u1;
      g.uv[3] = q.v1;
    }
  };
  if (style.shadow > 0) {
    const float d = std::max(1.f, std::round(float(px * .055)));
    const Color dark(.02, .06, .07, style.shadow * style.color.a);
    emit(d, d, dark);
    emit(-d * .5f, d, Color(dark.r, dark.g, dark.b, dark.a * .5));
  }
  emit(0, 0, style.color);
}

double UiRenderer::textWidth(const std::string& s, const TextStyle& style) { return font_.width(s, std::max(6.0, std::round(style.size * scale_)), style.weight, style.spacing * scale_) / scale_; }

double UiRenderer::paragraph(const std::string& s, const Rect& area, const TextStyle& style, double lineHeight, bool measureOnly) {
  const double px = std::max(6.0, std::round(style.size * scale_)), step = style.size * lineHeight;
  const auto lines = font_.wrap(s, px, style.weight, area.w * scale_);  // 複製一份：排版時快取可能重新配置
  if (!measureOnly) {
    const double x = style.align == Align::Center ? area.cx() : style.align == Align::Right ? area.right() : area.x;
    for (std::size_t i = 0; i < lines.size(); i++) text(lines[i], x, area.y + step * (static_cast<double>(i) + .5), style);
  }
  return step * static_cast<double>(lines.size());
}

void UiRenderer::icon(const IconAtlas::Uv& uv, const Rect& r, double alpha, double gray) {
  Shape& s = push(Kind::Icon, r, Color(1, 1, 1, alpha), Color(1, 1, 1, alpha), gray);
  s.uv[0] = uv.u0;
  s.uv[1] = uv.v0;
  s.uv[2] = uv.u1;
  s.uv[3] = uv.v1;
}

void UiRenderer::picture(GLuint texture, const Rect& r, double alpha) {
  flush();  // 圖片各自是獨立貼圖，前後的內容要分批畫
  glActiveTexture(GL_TEXTURE3);
  glBindTexture(GL_TEXTURE_2D, texture);
  push(Kind::Picture, r, Color(1, 1, 1, alpha), Color(1, 1, 1, alpha));
  flush();
}

void UiRenderer::pushClip(const Rect& r) {
  const Rect& c = clips_.back();
  const double x0 = std::max(c.x, r.x), y0 = std::max(c.y, r.y), x1 = std::min(c.right(), r.right()), y1 = std::min(c.bottom(), r.bottom());
  clips_.push_back({x0, y0, std::max(0.0, x1 - x0), std::max(0.0, y1 - y0)});
}

void UiRenderer::popClip() { clips_.pop_back(); }
void UiRenderer::pushAlpha(double a) { alphas_.push_back(alphas_.back() * a); }
void UiRenderer::popAlpha() { alphas_.pop_back(); }

}  // namespace fy
