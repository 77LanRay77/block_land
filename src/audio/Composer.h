// 方嶼 — 作曲：依照情境即興寫出五聲音階的短曲
#pragma once

#include <array>

#include "audio/AudioEngine.h"
#include "audio/SoundBank.h"
#include "core/Random.h"

namespace fy {

struct NoteEvent {
  SoundBank::Instrument instrument;
  int note;
  double volume, pan, delay;
};

class Composer {
 public:
  explicit Composer(u32 seed) : random_(seed) {}

  void setMood(MusicMood mood);

  // 推進一段時間；遇到拍點時，把要演奏的音交給 emit
  template <class F>
  void advance(double seconds, F&& emit) {
    if (mood_ == MusicMood::Silent) return;
    wait_ -= seconds;
    while (wait_ <= 0) {
      count_ = 0;
      wait_ += step();
      for (int i = 0; i < count_; i++) emit(events_[static_cast<std::size_t>(i)]);
    }
  }

 private:
  static constexpr int kSteps = 8, kBars = 16;  // 每小節 8 個八分音符
  static constexpr int kRest = -100;
  using Motif = std::array<int, kSteps>;        // 相對音級；kRest 為休止

  double step();    // 演奏目前這一拍，回傳到下一拍的秒數
  void compose();   // 寫一首新的
  Motif makeMotif(double density);
  void play(SoundBank::Instrument i, int note, double volume, double pan, double delay = 0);

  Random random_;
  MusicMood mood_ = MusicMood::Silent, next_ = MusicMood::Silent;
  double wait_ = 1.5, beat_ = .4, density_ = .5;
  int at_ = -1;                       // 目前在第幾個八分音符；-1 代表需要作新曲
  int tonic_ = 0, melody_ = 12;
  bool flute_ = true;
  std::array<int, kBars> roots_{};    // 每小節的根音
  Motif a_{}, b_{};
  std::array<NoteEvent, 12> events_{};
  int count_ = 0;
};

}  // namespace fy
