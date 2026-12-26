#include "audio/Synth.h"

namespace fy {

namespace {

double waveAt(Wave w, double phase) {
  const double p = phase - std::floor(phase);
  switch (w) {
    case Wave::Sine: return std::sin(p * kTau);
    case Wave::Triangle: return 1 - 4 * std::abs(p - .5);
    case Wave::Saw: return 2 * p - 1;
    case Wave::Square: return p < .5 ? 1 : -1;
  }
  return 0;
}

}  // namespace

Synth& Synth::tone(const Tone& t) {
  double phase = 0;
  for (std::size_t i = static_cast<std::size_t>(t.start * kSampleRate); i < length(); i++) {
    const double s = i / kSampleRate - t.start, e = t.env.at(s);
    if (s > t.env.attack + t.env.hold && e < 1e-4) break;
    double f = t.to + (t.from - t.to) * std::exp(-s / t.slide);
    if (t.vibrato > 0) f *= 1 + t.vibrato * std::sin(s * t.vibratoRate * kTau);
    phase += f / kSampleRate;
    double v = waveAt(t.wave, phase);
    if (t.drive > 0) v = std::tanh(v * (1 + t.drive * 4));
    out_[i] += v * e * t.gain;
  }
  return *this;
}

Synth& Synth::noise(const Noise& n) {
  Filter filter;
  for (std::size_t i = static_cast<std::size_t>(n.start * kSampleRate); i < length(); i++) {
    const double s = i / kSampleRate - n.start, e = n.env.at(s);
    if (s > n.env.attack + n.env.hold && e < 1e-4) break;
    const double f = n.to + (n.from - n.to) * std::exp(-s / n.slide);
    double v = filter.run(random_.range(-1, 1), f, n.q, n.mode);
    if (n.flutter > 0) v *= 1 - n.flutter * (.5 + .5 * std::sin(s * n.flutterRate * kTau));
    out_[i] += v * e * n.gain;
  }
  return *this;
}

Synth& Synth::grains(const Grains& g) {
  for (int k = 0; k < g.count; k++) {
    const double at = g.start + std::pow(random_.next(), g.skew) * g.seconds, f = g.low * std::pow(g.high / g.low, random_.next());
    const double loud = g.gain * random_.range(.3, 1), length = g.grain * random_.range(.6, 1.6);
    if (g.tonal) tone({.from = f, .to = f, .gain = loud, .start = at, .env = {.0008, 0, length}});
    else noise({.from = f, .to = f, .q = g.q, .gain = loud, .start = at, .env = {.0008, 0, length}});
  }
  return *this;
}

Synth& Synth::bell(double frequency, double gain, double decay, double start, double inharmonic) {
  constexpr double kPartials[] = {1, 2.01, 2.76, 4.07, 5.4, 6.8}, kGains[] = {1, .5, .42, .25, .16, .1};
  for (int i = 0; i < 6; i++) {
    const double f = frequency * mix(i + 1.0, kPartials[i], inharmonic);
    if (f < kSampleRate * .42) tone({.from = f, .to = f, .gain = gain * kGains[i], .start = start, .env = {.001, 0, decay / (1 + i * .7)}});
  }
  return *this;
}

Synth& Synth::pluck(double frequency, double gain, double decay, double brightness, double start) {
  // 延遲線長度取小數，音準才不會偏掉
  const double period = kSampleRate / frequency - .5;
  const auto n = static_cast<std::size_t>(period);
  const double fraction = period - static_cast<double>(n), damping = std::pow(.001, 1 / (frequency * decay));
  std::vector<double> line(n + 1);
  double soft = 0;
  for (double& v : line) {
    soft += (random_.range(-1, 1) - soft) * brightness;
    v = soft;
  }
  std::size_t at = 0;
  double last = 0;
  for (std::size_t i = static_cast<std::size_t>(start * kSampleRate); i < length(); i++) {
    const double a = line[at], b = line[(at + 1) % line.size()], v = a + (b - a) * (1 - fraction);
    out_[i] += v * gain;
    line[at] = (v * .5 + last * .5) * damping;
    last = v;
    at = (at + 1) % line.size();
  }
  return *this;
}

Synth& Synth::echo(double delay, double feedback, double wet) {
  const auto d = static_cast<std::size_t>(delay * kSampleRate);
  std::vector<double> line(d);
  std::size_t at = 0;
  for (double& v : out_) {
    const double e = line[at];
    line[at] = v + e * feedback;
    v += e * wet;
    at = (at + 1) % d;
  }
  return *this;
}

Clip Synth::finish(double peak) {
  double loudest = 1e-6;
  for (const double v : out_) loudest = std::max(loudest, std::abs(v));
  // 去掉尾端幾乎聽不到的部分
  std::size_t end = length();
  while (end > 1 && std::abs(out_[end - 1]) < loudest * .0008) end--;
  Clip clip(end);
  const std::size_t fade = std::min<std::size_t>(end, 480);
  for (std::size_t i = 0; i < end; i++) clip[i] = static_cast<float>(out_[i] / loudest * peak * (end - i < fade ? static_cast<double>(end - i) / fade : 1));
  return clip;
}

}  // namespace fy
