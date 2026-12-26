#include "render/Canvas.h"

#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>

#include <stdexcept>

namespace fy {

namespace {

CGColorSpaceRef srgb() {
  static CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  return space;
}

void setFill(CGContextRef c, const Color& k) { CGContextSetRGBFillColor(c, k.r, k.g, k.b, k.a); }
void setStroke(CGContextRef c, const Color& k) { CGContextSetRGBStrokeColor(c, k.r, k.g, k.b, k.a); }

void paintGradient(CGContextRef c, const Gradient& g) {
  std::vector<CGFloat> parts, at;
  for (const Gradient::Stop& s : g.stops) {
    parts.insert(parts.end(), {s.color.r, s.color.g, s.color.b, s.color.a});
    at.push_back(s.at);
  }
  CGGradientRef gradient = CGGradientCreateWithColorComponents(srgb(), parts.data(), at.data(), at.size());
  constexpr CGGradientDrawingOptions both = kCGGradientDrawsBeforeStartLocation | kCGGradientDrawsAfterEndLocation;
  if (g.radial) CGContextDrawRadialGradient(c, gradient, {g.x0, g.y0}, g.r0, {g.x1, g.y1}, g.r1, both);
  else CGContextDrawLinearGradient(c, gradient, {g.x0, g.y0}, {g.x1, g.y1}, both);
  CGGradientRelease(gradient);
}

// CoreGraphics 填色後會清掉路徑，這裡先留一份再放回去
class KeepPath {
 public:
  explicit KeepPath(CGContextRef c) : context_(c), path_(CGContextCopyPath(c)) {}
  ~KeepPath() {
    if (!path_) return;
    CGContextBeginPath(context_);
    CGContextAddPath(context_, path_);
    CGPathRelease(path_);
  }
  KeepPath(const KeepPath&) = delete;
  KeepPath& operator=(const KeepPath&) = delete;

 private:
  CGContextRef context_;
  CGPathRef path_;
};

}  // namespace

Canvas::Canvas(int width, int height) : width_(width), height_(height), data_(static_cast<std::size_t>(width) * height * 4) {
  context_ = CGBitmapContextCreate(data_.data(), width, height, 8, width * 4, srgb(), static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedLast) | static_cast<CGBitmapInfo>(kCGBitmapByteOrder32Big));
  if (!context_) throw std::runtime_error("無法建立畫布");
  CGContextTranslateCTM(context_, 0, height);
  CGContextScaleCTM(context_, 1, -1);
  CGContextSetLineJoin(context_, kCGLineJoinMiter);
}

Canvas::~Canvas() { CGContextRelease(context_); }

void Canvas::save() { CGContextSaveGState(context_); }
void Canvas::restore() { CGContextRestoreGState(context_); }
void Canvas::translate(double x, double y) { CGContextTranslateCTM(context_, x, y); }
void Canvas::rotate(double a) { CGContextRotateCTM(context_, a); }
void Canvas::scale(double x, double y) { CGContextScaleCTM(context_, x, y); }
void Canvas::setAlpha(double a) { CGContextSetAlpha(context_, a); }
void Canvas::setLineWidth(double w) { CGContextSetLineWidth(context_, w); }
void Canvas::setRoundCap(bool round) { CGContextSetLineCap(context_, round ? kCGLineCapRound : kCGLineCapButt); }

void Canvas::beginPath() { CGContextBeginPath(context_); }
void Canvas::moveTo(double x, double y) { CGContextMoveToPoint(context_, x, y); }
void Canvas::lineTo(double x, double y) {
  if (CGContextIsPathEmpty(context_)) CGContextMoveToPoint(context_, x, y);
  else CGContextAddLineToPoint(context_, x, y);
}
void Canvas::quadTo(double cx, double cy, double x, double y) { CGContextAddQuadCurveToPoint(context_, cx, cy, x, y); }
void Canvas::cubicTo(double ax, double ay, double bx, double by, double x, double y) { CGContextAddCurveToPoint(context_, ax, ay, bx, by, x, y); }
void Canvas::arc(double x, double y, double r, double from, double to) {
  if (to < from) to += kTau * std::ceil((from - to) / kTau);
  CGContextAddArc(context_, x, y, r, from, std::min(to, from + kTau), 0);
}
void Canvas::ellipse(double x, double y, double rx, double ry, double rotation, double from, double to) {
  save();
  translate(x, y);
  rotate(rotation);
  scale(rx, ry);
  arc(0, 0, 1, from, to);
  restore();
}
void Canvas::roundRect(double x, double y, double w, double h, double r) {
  r = std::min({r, w / 2, h / 2});
  CGPathRef path = CGPathCreateWithRoundedRect(CGRectMake(x, y, w, h), r, r, nullptr);
  CGContextAddPath(context_, path);
  CGPathRelease(path);
}
void Canvas::polygon(const std::vector<Vec2>& points) {
  beginPath();
  for (const Vec2& p : points) lineTo(p.x, p.y);
  closePath();
}
void Canvas::closePath() {
  if (!CGContextIsPathEmpty(context_)) CGContextClosePath(context_);
}
void Canvas::clip() { CGContextClip(context_); }

void Canvas::fill(const Color& c) {
  const KeepPath keep(context_);
  setFill(context_, c);
  CGContextFillPath(context_);
}
void Canvas::fill(const Gradient& g) {
  const KeepPath keep(context_);
  save();
  CGContextClip(context_);
  paintGradient(context_, g);
  restore();
}
void Canvas::stroke(const Color& c) {
  const KeepPath keep(context_);
  setStroke(context_, c);
  CGContextStrokePath(context_);
}
void Canvas::fillRect(double x, double y, double w, double h, const Color& c) {
  setFill(context_, c);
  CGContextFillRect(context_, CGRectMake(x, y, w, h));
}
void Canvas::fillRect(double x, double y, double w, double h, const Gradient& g) {
  save();
  CGContextClipToRect(context_, CGRectMake(x, y, w, h));
  paintGradient(context_, g);
  restore();
}
void Canvas::strokeRect(double x, double y, double w, double h, const Color& c) {
  setStroke(context_, c);
  CGContextStrokeRect(context_, CGRectMake(x, y, w, h));
}

std::vector<u8> Canvas::pixels() const {
  CGContextFlush(context_);
  std::vector<u8> out = data_;
  for (std::size_t i = 0; i < out.size(); i += 4) {
    const int a = out[i + 3];
    if (a == 0 || a == 255) continue;
    for (int k = 0; k < 3; k++) out[i + k] = static_cast<u8>(std::min(255, (out[i + k] * 255 + a / 2) / a));
  }
  return out;
}

void Canvas::setPixels(const std::vector<u8>& rgba) {
  CGContextFlush(context_);
  for (std::size_t i = 0; i < data_.size(); i += 4) {
    const int a = rgba[i + 3];
    for (int k = 0; k < 3; k++) data_[i + k] = static_cast<u8>((rgba[i + k] * a + 127) / 255);
    data_[i + 3] = static_cast<u8>(a);
  }
}

bool savePng(const std::string& path, int width, int height, const std::vector<u8>& rgba) {
  CGDataProviderRef provider = CGDataProviderCreateWithData(nullptr, rgba.data(), rgba.size(), nullptr);
  CGImageRef image = CGImageCreate(width, height, 8, 32, width * 4, srgb(), static_cast<CGBitmapInfo>(kCGImageAlphaLast) | static_cast<CGBitmapInfo>(kCGBitmapByteOrder32Big), provider, nullptr, false, kCGRenderingIntentDefault);
  CGDataProviderRelease(provider);
  if (!image) return false;
  CFURLRef url = CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8*>(path.data()), static_cast<CFIndex>(path.size()), false);
  CGImageDestinationRef file = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, nullptr);
  bool ok = false;
  if (file) {
    CGImageDestinationAddImage(file, image, nullptr);
    ok = CGImageDestinationFinalize(file);
    CFRelease(file);
  }
  CFRelease(url);
  CGImageRelease(image);
  return ok;
}

std::optional<Picture> loadPicture(const std::string& path) {
  CFURLRef url = CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8*>(path.data()), static_cast<CFIndex>(path.size()), false);
  CGImageSourceRef source = CGImageSourceCreateWithURL(url, nullptr);
  CFRelease(url);
  if (!source) return std::nullopt;
  CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, nullptr);
  CFRelease(source);
  if (!image) return std::nullopt;
  Picture p{static_cast<int>(CGImageGetWidth(image)), static_cast<int>(CGImageGetHeight(image)), {}};
  p.rgba.resize(static_cast<std::size_t>(p.width) * p.height * 4);
  CGContextRef context = CGBitmapContextCreate(p.rgba.data(), p.width, p.height, 8, p.width * 4, srgb(), static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedLast) | static_cast<CGBitmapInfo>(kCGBitmapByteOrder32Big));
  CGContextDrawImage(context, CGRectMake(0, 0, p.width, p.height), image);
  CGContextRelease(context);
  CGImageRelease(image);
  return p;
}

}  // namespace fy
