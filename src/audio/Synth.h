// 方嶼 — 聲音合成工具：用振盪器、濾波雜訊與撥弦模型疊出音效
#pragma once

#include <vector>

#include "core/Math.h"
#include "core/Random.h"

namespace fy {

inline constexpr double kSampleRate = 48000;
using Clip = std::vector<float>;  // 單聲道

// 音量包絡：線性起音、持續、指數衰減
struct Envelope {
  double attack = .002, hold = 0, decay = .1;  // decay 為衰減到 1/e 所需秒數
  double at(double t) const {
    if (t < 0) return 0;
    if (t < attack) return t / attack;
    t -= attack + hold;
    return t <= 0 ? 1 : std::exp(-t / decay);
  }
};

enum class Wave : u8 { Sine, Triangle, Saw, Square };

// 狀態變數濾波器：可即時改變截止頻率
class Filter {
 public:
  enum class Mode : u8 { Low, Band, High };
  double run(double in, double frequency, double q, Mode mode) {
    const double g = std::tan(kPi * std::min(frequency, kSampleRate * .45) / kSampleRate), k = 1 / q, a = 1 / (1 + g * (g + k));
    const double v1 = a * (s1_ + g * (in - s2_)), v2 = s2_ + g * v1;
    s1_ = 2 * v1 - s1_;
    s2_ = 2 * v2 - s2_;
    return mode == Mode::Low ? v2 : mode == Mode::Band ? v1 * k : in - k * v1 - v2;
  }

 private:
  double s1_ = 0, s2_ = 0;
};

class Synth {
 public:
  Synth(double seconds, u32 seed) : out_(static_cast<std::size_t>(seconds * kSampleRate)), random_(seed) {}

  struct Tone {
    double from = 440, to = 440;  // 音高滑動
    double gain = 1, start = 0;
    Envelope env = {};
    Wave wave = Wave::Sine;
    double slide = .1;            // 滑動的時間常數
    double vibrato = 0, vibratoRate = 6;
    double drive = 0;             // 加一點失真，聲音較粗
  };
  Synth& tone(const Tone& t);

  struct Noise {
    double from = 1000, to = 1000;  // 濾波頻率滑動
    double q = 1, gain = 1, start = 0;
    Envelope env = {};
    Filter::Mode mode = Filter::Mode::Band;
    double slide = .1;
    double flutter = 0, flutterRate = 20;  // 音量抖動，做出喘息或拍翅的感覺
  };
  Synth& noise(const Noise& n);

  // 許多短促的顆粒：碎石、樹葉、火花
  struct Grains {
    int count = 20;
    double seconds = .2, start = 0;
    double low = 1000, high = 4000;  // 每顆的頻率範圍
    double grain = .008, gain = 1, q = 3;
    bool tonal = false;              // 以純音取代雜訊（玻璃碎片）
    double skew = 1.6;               // 大於 1 時前面較密集
  };
  Synth& grains(const Grains& g);

  // 不諧和的金屬或玻璃泛音
  Synth& bell(double frequency, double gain, double decay, double start = 0, double inharmonic = 1);
  // 撥弦（Karplus–Strong）
  Synth& pluck(double frequency, double gain, double decay, double brightness, double start = 0);

  Synth& echo(double delay, double feedback, double mix);
  Clip finish(double peak = .9);  // 正規化並淡出尾端

  Random& random() { return random_; }

 private:
  std::size_t length() const { return out_.size(); }
  std::vector<double> out_;
  Random random_;
};

}  // namespace fy
