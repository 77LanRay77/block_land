#include "ui/Font.h"

#include <CoreText/CoreText.h>

#include <algorithm>
#include <cmath>

namespace fy {

namespace {

// CoreFoundation 物件的自動釋放
template <class T>
class Owned {
 public:
  explicit Owned(T ref) : ref_(ref) {}
  ~Owned() {
    if (ref_) CFRelease(ref_);
  }
  Owned(const Owned&) = delete;
  Owned& operator=(const Owned&) = delete;
  operator T() const { return ref_; }

 private:
  T ref_;
};

CFStringRef makeString(const std::string& s) {
  CFStringRef r = CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8*>(s.data()), static_cast<CFIndex>(s.size()), kCFStringEncodingUTF8, false);
  return r ? r : CFSTR("");
}

std::string keyOf(const std::string& text, double pixels, FontWeight weight, double extra) {
  std::string k = text;
  const int numbers[] = {static_cast<int>(std::lround(pixels * 8)), static_cast<int>(weight), static_cast<int>(std::lround(extra * 8))};
  k.append(reinterpret_cast<const char*>(numbers), sizeof numbers);
  return k;
}

}  // namespace

Font::Font() : texture_(GlTexture::make()) {
  glActiveTexture(GL_TEXTURE5);
  glBindTexture(GL_TEXTURE_2D, texture_.id());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  clear();
}

Font::~Font() {
  for (const void* f : known_) CFRelease(f);
  for (const auto& [key, f] : fonts_) CFRelease(f);
}

void Font::clear() {
  const std::vector<unsigned char> empty(static_cast<std::size_t>(kAtlas) * kAtlas, 0);
  glActiveTexture(GL_TEXTURE5);
  glBindTexture(GL_TEXTURE_2D, texture_.id());
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, kAtlas, kAtlas, 0, GL_RED, GL_UNSIGNED_BYTE, empty.data());
  shelfX_ = shelfY_ = 1;
  shelfHeight_ = 0;
  full_ = false;
  glyphs_.clear();
  lines_.clear();
  wrapped_.clear();
}

void Font::beginFrame() {
  if (full_) clear();
  if (lines_.size() > 6000) lines_.clear();  // 只丟掉排版結果，字圖仍然保留
  if (wrapped_.size() > 1000) wrapped_.clear();
}

const void* Font::fontFor(double pixels, FontWeight weight) {
  const long long key = std::llround(pixels * 8) * 4 + static_cast<int>(weight);
  auto it = fonts_.find(key);
  if (it == fonts_.end()) {
    const CFStringRef names[] = {CFSTR("PingFangTC-Regular"), CFSTR("PingFangTC-Medium"), CFSTR("PingFangTC-Semibold")};
    it = fonts_.emplace(key, CTFontCreateWithName(names[static_cast<int>(weight)], pixels, nullptr)).first;
  }
  return it->second;
}

int Font::internFont(const void* font) {
  for (std::size_t i = 0; i < known_.size(); i++)
    if (known_[i] == font || CFEqual(known_[i], font)) return static_cast<int>(i);
  known_.push_back(CFRetain(font));
  return static_cast<int>(known_.size()) - 1;
}

const Font::Glyph& Font::glyph(int font, unsigned short id) {
  const long long key = static_cast<long long>(font) << 16 | id;
  if (const auto it = glyphs_.find(key); it != glyphs_.end()) return it->second;
  Glyph& g = glyphs_[key];
  const auto face = static_cast<CTFontRef>(known_[static_cast<std::size_t>(font)]);
  const CGGlyph code = id;
  CGRect bounds;
  CTFontGetBoundingRectsForGlyphs(face, kCTFontOrientationHorizontal, &code, &bounds, 1);
  if (bounds.size.width < .01 || bounds.size.height < .01) return g;  // 空白
  const int left = static_cast<int>(std::floor(bounds.origin.x)) - 1, bottom = static_cast<int>(std::floor(bounds.origin.y)) - 1;
  const int w = static_cast<int>(std::ceil(bounds.origin.x + bounds.size.width)) + 1 - left, h = static_cast<int>(std::ceil(bounds.origin.y + bounds.size.height)) + 1 - bottom;
  if (shelfX_ + w + 1 > kAtlas) {
    shelfX_ = 1;
    shelfY_ += shelfHeight_ + 1;
    shelfHeight_ = 0;
  }
  if (w + 2 > kAtlas || shelfY_ + h + 1 > kAtlas) {
    full_ = true;
    return g;
  }
  std::vector<unsigned char> pixels(static_cast<std::size_t>(w) * h, 0);
  const Owned<CGColorSpaceRef> gray(CGColorSpaceCreateDeviceGray());
  const Owned<CGContextRef> context(CGBitmapContextCreate(pixels.data(), static_cast<std::size_t>(w), static_cast<std::size_t>(h), 8, static_cast<std::size_t>(w), gray, kCGImageAlphaNone));
  CGContextSetGrayFillColor(context, 1, 1);
  CGContextSetAllowsFontSmoothing(context, false);
  const CGPoint origin = CGPointMake(-left, -bottom);
  CTFontDrawGlyphs(face, &code, &origin, 1, context);
  CGContextFlush(context);

  glActiveTexture(GL_TEXTURE5);
  glBindTexture(GL_TEXTURE_2D, texture_.id());
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexSubImage2D(GL_TEXTURE_2D, 0, shelfX_, shelfY_, w, h, GL_RED, GL_UNSIGNED_BYTE, pixels.data());
  constexpr float k = 1.f / kAtlas;
  g = {float(left), float(-(bottom + h)), float(w), float(h), shelfX_ * k, shelfY_ * k, (shelfX_ + w) * k, (shelfY_ + h) * k};
  shelfX_ += w + 1;
  shelfHeight_ = std::max(shelfHeight_, h);
  return g;
}

const Font::Line& Font::layout(const std::string& text, double pixels, FontWeight weight, double spacing) {
  const std::string key = keyOf(text, pixels, weight, spacing);
  if (const auto it = lines_.find(key); it != lines_.end()) return it->second;
  Line line;
  if (!text.empty()) {
    const Owned<CFStringRef> string(makeString(text));
    const Owned<CFNumberRef> kern(CFNumberCreate(nullptr, kCFNumberDoubleType, &spacing));
    const void* names[] = {kCTFontAttributeName, kCTKernAttributeName};
    const void* values[] = {fontFor(pixels, weight), static_cast<CFNumberRef>(kern)};
    const Owned<CFDictionaryRef> attributes(CFDictionaryCreate(nullptr, names, values, spacing != 0 ? 2 : 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
    const Owned<CFAttributedStringRef> attributed(CFAttributedStringCreate(nullptr, string, attributes));
    const Owned<CTLineRef> ct(CTLineCreateWithAttributedString(attributed));
    line.width = CTLineGetTypographicBounds(ct, nullptr, nullptr, nullptr) - spacing;
    const CFArrayRef runs = CTLineGetGlyphRuns(ct);
    for (CFIndex r = 0; r < CFArrayGetCount(runs); r++) {
      const auto run = static_cast<CTRunRef>(CFArrayGetValueAtIndex(runs, r));
      const int font = internFont(CFDictionaryGetValue(CTRunGetAttributes(run), kCTFontAttributeName));
      const auto n = static_cast<std::size_t>(CTRunGetGlyphCount(run));
      std::vector<CGGlyph> ids(n);
      std::vector<CGPoint> at(n);
      CTRunGetGlyphs(run, CFRangeMake(0, 0), ids.data());
      CTRunGetPositions(run, CFRangeMake(0, 0), at.data());
      for (std::size_t i = 0; i < n; i++) {
        const Glyph& g = glyph(font, ids[i]);
        if (g.w > 0) line.quads.push_back({std::round(float(at[i].x)) + g.left, g.top - std::round(float(at[i].y)), g.w, g.h, g.u0, g.v0, g.u1, g.v1});
      }
    }
  }
  return lines_[key] = std::move(line);
}

const std::vector<std::string>& Font::wrap(const std::string& text, double pixels, FontWeight weight, double maxWidth) {
  const std::string key = keyOf(text, pixels, weight, maxWidth);
  if (const auto it = wrapped_.find(key); it != wrapped_.end()) return it->second;
  std::vector<std::string> out;
  const Owned<CFStringRef> string(makeString(text));
  const void* names[] = {kCTFontAttributeName};
  const void* values[] = {fontFor(pixels, weight)};
  const Owned<CFDictionaryRef> attributes(CFDictionaryCreate(nullptr, names, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
  const Owned<CFAttributedStringRef> attributed(CFAttributedStringCreate(nullptr, string, attributes));
  const Owned<CTTypesetterRef> setter(CTTypesetterCreateWithAttributedString(attributed));
  const CFIndex length = CFStringGetLength(string);
  for (CFIndex at = 0; at < length;) {
    const CFIndex n = std::max<CFIndex>(1, CTTypesetterSuggestLineBreak(setter, at, maxWidth));
    const Owned<CFStringRef> part(CFStringCreateWithSubstring(nullptr, string, CFRangeMake(at, n)));
    std::vector<char> buffer(static_cast<std::size_t>(CFStringGetMaximumSizeForEncoding(n, kCFStringEncodingUTF8)) + 1);
    CFStringGetCString(part, buffer.data(), static_cast<CFIndex>(buffer.size()), kCFStringEncodingUTF8);
    std::string line = buffer.data();
    while (!line.empty() && (line.back() == ' ' || line.back() == '\n')) line.pop_back();
    out.push_back(std::move(line));
    at += n;
  }
  return wrapped_[key] = std::move(out);
}

std::vector<unsigned char> Font::rasterize(const std::string& character, int size) {
  std::vector<unsigned char> pixels(static_cast<std::size_t>(size) * size, 0);
  const Owned<CGColorSpaceRef> gray(CGColorSpaceCreateDeviceGray());
  const Owned<CGContextRef> context(CGBitmapContextCreate(pixels.data(), static_cast<std::size_t>(size), static_cast<std::size_t>(size), 8, static_cast<std::size_t>(size), gray, kCGImageAlphaNone));
  const Owned<CTFontRef> font(CTFontCreateWithName(CFSTR("PingFangTC-Medium"), size * 1.02, nullptr));
  const Owned<CGColorRef> white(CGColorCreateGenericGray(1, 1));
  const void* names[] = {kCTFontAttributeName, kCTForegroundColorAttributeName};
  const void* values[] = {static_cast<CTFontRef>(font), static_cast<CGColorRef>(white)};
  const Owned<CFDictionaryRef> attributes(CFDictionaryCreate(nullptr, names, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
  const Owned<CFStringRef> string(makeString(character));
  const Owned<CFAttributedStringRef> attributed(CFAttributedStringCreate(nullptr, string, attributes));
  const Owned<CTLineRef> line(CTLineCreateWithAttributedString(attributed));
  const CGRect box = CTLineGetImageBounds(line, context);
  CGContextSetTextPosition(context, (size - box.size.width) / 2 - box.origin.x, (size - box.size.height) / 2 - box.origin.y);
  CTLineDraw(line, context);
  CGContextFlush(context);
  return pixels;
}

}  // namespace fy
