#include "audio/Composer.h"

namespace fy {

using Instrument = SoundBank::Instrument;

void Composer::setMood(MusicMood mood) {
  if (mood == next_) return;
  next_ = mood;
  // 開始畫面與安靜狀態立刻切換；遊戲中則等這首彈完
  if (mood == MusicMood::Silent || mood == MusicMood::Title || mood_ == MusicMood::Silent || mood_ == MusicMood::Title) {
    const bool fromTitle = mood_ == MusicMood::Title;
    mood_ = mood;
    at_ = -1;
    wait_ = mood == MusicMood::Title ? .8 : fromTitle ? 8 : 5;
  }
}

Composer::Motif Composer::makeMotif(double density) {
  Motif m;
  m.fill(kRest);
  int at = random_.between(-1, 1);
  for (int i = 0; i < kSteps; i++) {
    const bool strong = i % 4 == 0;
    if (!random_.chance(strong ? .55 + density * .45 : i % 2 == 0 ? density * .8 : density * .35)) continue;
    m[static_cast<std::size_t>(i)] = at;
    at += random_.pick({-2, -1, -1, 1, 1, 2});
    at = std::clamp(at, -3, 4);
  }
  if (m[0] == kRest) m[0] = 0;
  return m;
}

void Composer::compose() {
  mood_ = next_;
  at_ = 0;
  // 根音走向（五聲音階的級數）
  static constexpr int kDay[][4] = {{0, 3, 4, 3}, {0, 1, 3, 0}, {4, 1, 3, 0}, {0, 4, 1, 3}};
  static constexpr int kDark[][4] = {{0, 0, 3, 1}, {0, 2, 1, 0}, {0, 3, 0, 1}};
  const bool dark = mood_ == MusicMood::Night || mood_ == MusicMood::Cave;
  const int* first = dark ? kDark[random_.below(3)] : kDay[random_.below(4)];
  const int* second = dark ? kDark[random_.below(3)] : kDay[random_.below(4)];
  for (int i = 0; i < kBars; i++) roots_[static_cast<std::size_t>(i)] = (i / 4 == 2 ? second : first)[i % 4];
  switch (mood_) {
    case MusicMood::Title: beat_ = .38; density_ = .62; tonic_ = 0; break;
    case MusicMood::Night: beat_ = .5; density_ = .34; tonic_ = 4; break;  // 以羽為主音，聽起來像小調
    case MusicMood::Cave: beat_ = .68; density_ = .2; tonic_ = 4; break;
    default: beat_ = random_.range(.36, .44); density_ = random_.range(.4, .6); tonic_ = random_.pick({0, 0, 3}); break;
  }
  a_ = makeMotif(density_);
  b_ = makeMotif(density_ * .9);
  flute_ = mood_ == MusicMood::Title || (mood_ != MusicMood::Cave && random_.chance(.6));
  melody_ = 12;
}

void Composer::play(Instrument i, int note, double volume, double pan, double delay) {
  if (count_ >= static_cast<int>(events_.size())) return;
  while (note < 0) note += 5;
  while (note >= SoundBank::kNotes) note -= 5;
  events_[static_cast<std::size_t>(count_++)] = {i, note, volume, pan, delay};
}

double Composer::step() {
  if (at_ < 0) compose();
  const int bar = at_ / kSteps, beat = at_ % kSteps, section = bar / 4;
  const int root = tonic_ + roots_[static_cast<std::size_t>(bar)];
  const bool cave = mood_ == MusicMood::Cave, last = bar == kBars - 1;
  auto human = [&] { return random_.range(0, .018); };  // 一點點人味

  // 伴奏：低音與分解和弦
  if (beat == 0) {
    play(Instrument::Zither, root, cave ? .5 : .55, -.15, human());
    if (section > 0 || last) play(Instrument::Zither, root + 5, .3, -.1, .03 + human());
  }
  static constexpr int kArpeggio[kSteps] = {0, 3, 5, 7, 8, 7, 5, 3};
  if (!cave && beat > 0 && !last && random_.chance(.35 + density_ * .7 - (beat % 2) * .25)) play(Instrument::Zither, root + kArpeggio[beat], random_.range(.16, .26), -.3 + beat * .08, human());

  // 旋律：第一句與第三句略有變化，最後一小節收在主音
  if (last) {
    if (beat == 0) play(flute_ ? Instrument::Flute : Instrument::Zither, tonic_ + 10, .42, .15, human());
    if (beat == 2) play(Instrument::Bell, tonic_ + 15, .16, .35, human());
  } else if (section > 0 || mood_ == MusicMood::Title) {
    const Motif& motif = section == 2 ? b_ : a_;
    int degree = motif[static_cast<std::size_t>(beat)];
    if (bar % 4 == 3 && beat > 3) degree = kRest;  // 句尾換氣
    if (degree != kRest) {
      int target = 10 + root % 5 + degree + (bar % 2 ? 1 : 0);
      if (random_.chance(.12)) target += random_.pick({-1, 1});
      // 避免跳得太遠
      while (target - melody_ > 4) target -= 5;
      while (melody_ - target > 4) target += 5;
      melody_ = std::clamp(target, 8, 19);
      const bool strong = beat % 4 == 0;
      play(flute_ ? Instrument::Flute : Instrument::Zither, melody_, strong ? .4 : .3, .15, human());
      if (!flute_ && random_.chance(.12)) play(Instrument::Zither, melody_ + 1, .16, .15, -0.0 + .06);  // 裝飾音
    }
  }
  if (random_.chance(cave ? .07 : .045)) play(Instrument::Bell, root % 5 + 15 + random_.pick({0, 2, 3}), .11, random_.range(-.6, .6), human());

  if (++at_ < kSteps * kBars) return beat_;
  // 曲與曲之間留一段安靜，讓環境音出來
  at_ = -1;
  return mood_ == MusicMood::Title ? 5 : random_.range(45, 100);
}

}  // namespace fy
