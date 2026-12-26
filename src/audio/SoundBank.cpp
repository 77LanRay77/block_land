#include "audio/SoundBank.h"

#include "core/ThreadPool.h"

namespace fy {

using Mode = Filter::Mode;

std::shared_ptr<SoundBank> SoundBank::create(ThreadPool& pool) {
  auto bank = std::make_shared<SoundBank>();
  for (int i = 0; i < static_cast<int>(Sound::Count); i++)
    pool.submit([bank, i] { bank->store(bank->sounds_[static_cast<std::size_t>(i)], make(static_cast<Sound>(i))); });
  for (int m = 0; m < kMaterials; m++)
    pool.submit([bank, m] {
      for (int a = 0; a < static_cast<int>(BlockSound::Count); a++)
        for (int v = 0; v < kVariants; v++) {
          const auto action = static_cast<BlockSound>(a);
          const auto material = static_cast<SoundType>(m);
          bank->store(bank->blocks_[blockSlot(action, material, v)], makeBlock(action, material, v));
        }
    });
  for (int i = 0; i < static_cast<int>(Instrument::Count); i++)
    for (int n = 0; n < kNotes; n++)
      pool.submit([bank, i, n] { bank->store(bank->notes_[static_cast<std::size_t>(i)][static_cast<std::size_t>(n)], makeNote(static_cast<Instrument>(i), n)); });
  for (int k = 0; k < static_cast<int>(Nature::Count); k++)
    for (int v = 0; v < kNatureVariants; v++)
      pool.submit([bank, k, v] { bank->store(bank->nature_[static_cast<std::size_t>(k)][static_cast<std::size_t>(v)], makeNature(static_cast<Nature>(k), v)); });
  return bank;
}

void SoundBank::store(Slot& slot, Clip clip) {
  auto owned = std::make_unique<Clip>(std::move(clip));
  const Clip* p = owned.get();
  {
    std::lock_guard lock(mutex_);
    clips_.push_back(std::move(owned));
  }
  slot.store(p, std::memory_order_release);
}

// ───────────────────────── 樂器 ─────────────────────────

double SoundBank::noteFrequency(int note) {
  constexpr int kScale[] = {0, 2, 4, 7, 9};  // 宮商角徵羽
  const int semitones = kScale[note % 5] + 12 * (note / 5);
  return 73.416 * std::pow(2, semitones / 12.0);  // 從 D2 開始
}

Clip SoundBank::makeNote(Instrument i, int note) {
  const double f = noteFrequency(note);
  const u32 seed = 900u + static_cast<u32>(note) * 7u + static_cast<u32>(i);
  switch (i) {
    case Instrument::Zither: {  // 古箏
      const double decay = 4.2 * std::pow(.86, note / 3.0);
      return Synth(3.6, seed).pluck(f, 1, decay, .55).pluck(f * 1.0015, .5, decay, .3).noise({.from = 2600, .to = 1200, .q = 1.5, .gain = .12, .env = {.0005, 0, .008}}).finish(.8);
    }
    case Instrument::Flute: {  // 竹笛
      Synth s(2.6, seed);
      s.tone({.from = f * .985, .to = f, .gain = 1, .env = {.09, 1.0, .35}, .slide = .04, .vibrato = .006, .vibratoRate = 5});
      s.tone({.from = f * 2, .to = f * 2, .gain = .22, .env = {.12, .9, .3}, .vibrato = .006, .vibratoRate = 5});
      s.tone({.from = f * 3, .to = f * 3, .gain = .06, .env = {.12, .8, .25}});
      s.noise({.from = f * 2.4, .to = f * 2.4, .q = 1.2, .gain = .16, .env = {.03, .9, .3}});
      return s.finish(.7);
    }
    default: return Synth(3.2, seed).bell(f * 2, 1, 1.1, 0, .35).finish(.6);  // 小鐘琴
  }
}

// ───────────────────────── 環境 ─────────────────────────

Clip SoundBank::makeNature(Nature n, int variant) {
  Synth s(1.8, 1300u + static_cast<u32>(variant) * 31u + static_cast<u32>(n));
  Random& r = s.random();
  if (n == Nature::Drip) {  // 洞穴裡的水滴
    const double f = r.range(700, 1500);
    return s.tone({.from = f, .to = f * 1.9, .gain = 1, .env = {.002, 0, .03}, .slide = .03}).tone({.from = f * .7, .to = f * 1.2, .gain = .4, .start = .06, .env = {.002, 0, .03}, .slide = .03}).echo(.13, .45, .5).finish(.6);
  }
  // 小鳥：每一種都有固定的音型，重複二到四次
  const double base = r.range(2300, 4200), gap = r.range(.09, .2);
  const int repeats = r.between(2, 4), syllables = r.between(1, 3);
  std::vector<double> from, to;
  for (int i = 0; i < syllables; i++) {
    from.push_back(base * r.range(.8, 1.25));
    to.push_back(base * r.range(.7, 1.35));
  }
  double t = 0;
  for (int k = 0; k < repeats; k++)
    for (std::size_t i = 0; i < from.size(); i++) {
      s.tone({.from = from[i], .to = to[i], .gain = 1, .start = t, .env = {.008, .015, .022}, .slide = .04, .vibrato = .015, .vibratoRate = 30});
      t += gap * (i + 1 == from.size() ? 1.5 : .8);
    }
  return s.echo(.07, .3, .2).finish(.5);
}

// ───────────────────────── 方塊材質 ─────────────────────────

Clip SoundBank::makeBlock(BlockSound action, SoundType material, int variant) {
  const bool step = action == BlockSound::Step, broken = action == BlockSound::Break, place = action == BlockSound::Place;
  const u32 seed = static_cast<u32>(material) * 101u + static_cast<u32>(action) * 13u + static_cast<u32>(variant) + 1;
  Synth s(broken ? .6 : .32, seed);
  const double v = s.random().range(.9, 1.12);                      // 音高變化
  const double body = broken ? 1.5 : place ? 1.15 : step ? .7 : 1;  // 份量
  const double tail = broken ? 2.4 : place ? 1.2 : step ? .8 : 1;
  const int bits = broken ? 26 : place ? 8 : step ? 7 : 6;
  switch (material) {
    case SoundType::Stone:
      s.noise({.from = 2400 * v, .to = 900 * v, .q = .9, .gain = 1, .env = {.001, 0, .022 * tail}, .slide = .02});
      s.tone({.from = 210 * v, .to = 120 * v, .gain = .7 * body, .env = {.001, 0, .03 * tail}, .slide = .02});
      if (broken) s.grains({.count = bits, .seconds = .24, .low = 900, .high = 3200, .grain = .009, .gain = .7});
      break;
    case SoundType::Grass:
      s.noise({.from = 3600 * v, .to = 2200 * v, .q = .7, .gain = .5, .env = {.012, .01, .035 * tail}});
      s.grains({.count = bits * 2, .seconds = .12 * tail, .low = 2200, .high = 6500, .grain = .006, .gain = .8, .q = 2});
      s.tone({.from = 130 * v, .to = 80, .gain = .35 * body, .env = {.003, 0, .03}});
      break;
    case SoundType::Soil:
      s.noise({.from = 900 * v, .to = 420 * v, .q = .8, .gain = 1, .env = {.004, .004, .04 * tail}});
      s.grains({.count = bits, .seconds = .1 * tail, .low = 700, .high = 2600, .grain = .008, .gain = .6});
      s.tone({.from = 120 * v, .to = 70, .gain = .6 * body, .env = {.002, 0, .04}});
      break;
    case SoundType::Wood:
      s.tone({.from = 330 * v, .to = 230 * v, .gain = 1, .env = {.001, 0, .035 * tail}, .slide = .012});
      s.tone({.from = 560 * v, .to = 480 * v, .gain = .45, .env = {.001, 0, .022 * tail}});
      s.tone({.from = 160 * v, .to = 120 * v, .gain = .7 * body, .env = {.001, 0, .05 * tail}});
      s.noise({.from = 2800 * v, .to = 1400, .q = 1, .gain = .5, .env = {.0008, 0, .01 * tail}});
      if (broken) s.grains({.count = 16, .seconds = .2, .low = 500, .high = 2400, .grain = .012, .gain = .7});
      break;
    case SoundType::Sand:
      s.noise({.from = 2600 * v, .to = 1700 * v, .q = .6, .gain = 1, .env = {.02, .01, .05 * tail}});
      s.noise({.from = 6000, .to = 4200, .q = .8, .gain = .35, .env = {.015, 0, .04 * tail}});
      break;
    case SoundType::Gravel:
      s.grains({.count = bits * 3, .seconds = .15 * tail, .low = 900, .high = 4200, .grain = .007, .gain = 1, .q = 4});
      s.noise({.from = 1500 * v, .to = 800, .q = .8, .gain = .5, .env = {.004, 0, .04 * tail}});
      break;
    case SoundType::Leaf:
      s.grains({.count = bits * 3, .seconds = .16 * tail, .low = 3200, .high = 8500, .grain = .005, .gain = .8, .q = 1.6});
      s.noise({.from = 5200 * v, .to = 3400, .q = .6, .gain = .4, .env = {.015, 0, .05 * tail}});
      break;
    case SoundType::Glass:
      if (broken) {
        s.grains({.count = 30, .seconds = .32, .low = 2200, .high = 8200, .grain = .03, .gain = .7, .tonal = true});
        s.noise({.from = 6200, .to = 3600, .q = .7, .gain = .7, .env = {.001, 0, .05}});
      } else {
        s.bell(1500 * v, .8, .05 * tail);
        s.noise({.from = 4200, .to = 3000, .q = 1, .gain = .4, .env = {.0006, 0, .012}});
      }
      break;
    case SoundType::Snow:
      s.noise({.from = 1500 * v, .to = 900 * v, .q = 1.3, .gain = .9, .env = {.02, .01, .045 * tail}, .flutter = .5, .flutterRate = 60});
      s.grains({.count = bits * 2, .seconds = .1 * tail, .low = 1200, .high = 3600, .grain = .006, .gain = .6});
      break;
    case SoundType::Cloth:
      s.noise({.from = 700 * v, .to = 380 * v, .q = .7, .gain = 1, .env = {.012, .01, .05 * tail}});
      s.noise({.from = 3000, .to = 2000, .q = .7, .gain = .16, .env = {.01, 0, .03 * tail}});
      break;
    case SoundType::Metal:
      s.bell(430 * v, .8, .12 * tail);
      s.noise({.from = 3600, .to = 2400, .q = 1.2, .gain = .5, .env = {.0006, 0, .012}});
      break;
    case SoundType::Water:
      for (int i = 0; i < 5; i++) {
        const double at = s.random().range(0, .12), f = s.random().range(420, 900);
        s.tone({.from = f, .to = f * 1.7, .gain = .5, .start = at, .env = {.004, 0, .03}, .slide = .05});
      }
      s.noise({.from = 1200, .to = 700, .q = .7, .gain = .5, .env = {.01, 0, .07 * tail}});
      break;
  }
  return s.finish(.85);
}

// ───────────────────────── 其他音效 ─────────────────────────

Clip SoundBank::make(Sound sound) {
  const u32 seed = 5000u + static_cast<u32>(sound) * 17u;
  auto synth = [seed](double seconds) { return Synth(seconds, seed); };
  // 沿著五聲音階往上彈的琶音，用在各種「完成」的提示
  auto arpeggio = [&](std::initializer_list<int> notes, double gap, double decay) {
    Synth s(gap * static_cast<double>(notes.size()) + decay * 3.2, seed);
    double t = 0;
    for (const int n : notes) {
      s.pluck(noteFrequency(n), .9, decay * 2.4, .5, t).bell(noteFrequency(n) * 2, .16, decay, t, .2);
      t += gap;
    }
    return s.finish(.75);
  };

  switch (sound) {
    // 介面
    case Sound::Click: return synth(.12).tone({.from = 880, .to = 620, .gain = 1, .env = {.001, 0, .016}, .slide = .01}).noise({.from = 3200, .to = 2400, .gain = .3, .env = {.0006, 0, .006}}).finish(.4);
    case Sound::Open: return synth(.3).noise({.from = 700, .to = 2200, .q = .8, .gain = .7, .env = {.03, .02, .06}, .slide = .08}).tone({.from = 294, .to = 392, .gain = .3, .env = {.01, 0, .07}, .slide = .04}).finish(.4);
    case Sound::Close: return synth(.3).noise({.from = 2000, .to = 600, .q = .8, .gain = .7, .env = {.02, .01, .06}, .slide = .07}).tone({.from = 392, .to = 262, .gain = .3, .env = {.008, 0, .06}, .slide = .04}).finish(.4);
    case Sound::Page: return synth(.3).noise({.from = 2400, .to = 4600, .q = .7, .gain = 1, .env = {.03, .02, .04}, .slide = .06, .flutter = .5, .flutterRate = 38}).finish(.45);
    case Sound::Refuse: return synth(.3).tone({.from = 196, .to = 165, .gain = 1, .env = {.004, .03, .05}, .wave = Wave::Triangle}).tone({.from = 156, .to = 139, .gain = .8, .start = .09, .env = {.004, .03, .06}, .wave = Wave::Triangle}).finish(.45);
    case Sound::Craft: return synth(.5).tone({.from = 310, .to = 230, .gain = .9, .env = {.001, 0, .035}, .slide = .012}).tone({.from = 390, .to = 290, .gain = .9, .start = .1, .env = {.001, 0, .04}, .slide = .012}).noise({.from = 2600, .to = 1500, .gain = .4, .env = {.001, 0, .012}}).noise({.from = 2900, .to = 1500, .gain = .4, .start = .1, .env = {.001, 0, .012}}).finish(.65);
    case Sound::Quest: return arpeggio({10, 12, 13, 15}, .1, .7);
    // 玩家
    case Sound::Hurt: return synth(.3).tone({.from = 260, .to = 120, .gain = 1, .env = {.002, .01, .06}, .wave = Wave::Triangle, .slide = .05, .drive = .5}).noise({.from = 900, .to = 400, .gain = .7, .env = {.001, 0, .04}}).finish(.75);
    case Sound::Death: return synth(1.6).tone({.from = 220, .to = 65, .gain = 1, .env = {.004, .1, .5}, .wave = Wave::Triangle, .slide = .4}).pluck(noteFrequency(7), .7, 2, .4, .12).pluck(noteFrequency(5), .7, 2, .4, .4).pluck(noteFrequency(2), .8, 2.4, .4, .74).finish(.75);
    case Sound::Swing: return synth(.3).noise({.from = 500, .to = 2600, .q = 1.6, .gain = 1, .env = {.05, 0, .045}, .slide = .07}).finish(.5);
    case Sound::Hit: return synth(.25).noise({.from = 1100, .to = 500, .gain = .9, .env = {.001, 0, .03}}).tone({.from = 190, .to = 90, .gain = 1, .env = {.001, 0, .045}, .slide = .03}).finish(.8);
    case Sound::HitFoe: return synth(.3).noise({.from = 1800, .to = 700, .gain = .9, .env = {.001, 0, .035}}).tone({.from = 240, .to = 95, .gain = 1, .env = {.001, 0, .055}, .slide = .03}).tone({.from = 720, .to = 560, .gain = .25, .env = {.001, 0, .05}}).finish(.85);
    case Sound::Eat: return synth(.24).grains({.count = 16, .seconds = .11, .low = 700, .high = 2800, .grain = .011, .gain = 1, .q = 2.4}).noise({.from = 800, .to = 500, .gain = .5, .env = {.004, 0, .04}}).finish(.7);
    case Sound::Drink: return synth(.5).tone({.from = 300, .to = 620, .gain = .8, .env = {.01, 0, .05}, .slide = .06}).tone({.from = 320, .to = 680, .gain = .8, .start = .16, .env = {.01, 0, .05}, .slide = .06}).finish(.6);
    case Sound::Pickup: return synth(.2).tone({.from = 520, .to = 980, .gain = 1, .env = {.002, 0, .03}, .slide = .03}).finish(.5);
    case Sound::Pop: return synth(.2).tone({.from = 300, .to = 760, .gain = 1, .env = {.002, 0, .035}, .slide = .025}).finish(.6);
    case Sound::ToolBreak: return synth(.5).grains({.count = 16, .seconds = .18, .low = 600, .high = 3400, .grain = .014, .gain = 1}).tone({.from = 420, .to = 150, .gain = .8, .env = {.001, 0, .06}, .slide = .04}).bell(900, .25, .15).finish(.8);
    case Sound::Till: return synth(.4).noise({.from = 700, .to = 1600, .q = .8, .gain = 1, .env = {.02, .03, .06}, .slide = .1}).grains({.count = 20, .seconds = .2, .low = 800, .high = 3000, .grain = .008, .gain = .7}).finish(.7);
    case Sound::Pour: return synth(.9).noise({.from = 1400, .to = 900, .q = .8, .gain = .6, .env = {.05, .3, .14}, .flutter = .5, .flutterRate = 17}).grains({.count = 26, .seconds = .55, .low = 420, .high = 1300, .grain = .025, .gain = .7, .tonal = true, .skew = 1}).finish(.65);
    case Sound::Splash: return synth(.9).noise({.from = 2600, .to = 700, .q = .6, .gain = 1, .env = {.004, .03, .15}, .slide = .12}).grains({.count = 30, .seconds = .5, .low = 500, .high = 1800, .grain = .02, .gain = .45, .tonal = true}).finish(.8);
    case Sound::Swim: return synth(.6).noise({.from = 900, .to = 500, .q = .7, .gain = 1, .env = {.09, .05, .11}, .flutter = .4, .flutterRate = 11}).grains({.count = 10, .seconds = .3, .low = 420, .high = 1000, .grain = .02, .gain = .3, .tonal = true}).finish(.5);
    case Sound::Sleep: return arpeggio({12, 10, 8, 5}, .28, .9);
    // 生物
    case Sound::Deer: return synth(.6).tone({.from = 620, .to = 1050, .gain = 1, .env = {.03, .1, .09}, .slide = .1, .vibrato = .02, .vibratoRate = 14}).tone({.from = 1240, .to = 2100, .gain = .3, .env = {.03, .1, .07}, .slide = .1}).finish(.5);
    case Sound::Boar: return synth(.55).tone({.from = 130, .to = 85, .gain = 1, .env = {.01, .12, .07}, .wave = Wave::Saw, .slide = .12, .vibrato = .08, .vibratoRate = 31, .drive = .5}).noise({.from = 600, .to = 380, .q = 1.2, .gain = .9, .env = {.01, .12, .06}, .flutter = .8, .flutterRate = 31}).finish(.6);
    case Sound::Bear: return synth(1.1).tone({.from = 92, .to = 62, .gain = 1, .env = {.06, .35, .16}, .wave = Wave::Saw, .slide = .4, .vibrato = .05, .vibratoRate = 23, .drive = .7}).noise({.from = 420, .to = 260, .q = 1, .gain = 1, .env = {.06, .35, .15}, .flutter = .6, .flutterRate = 23}).finish(.7);
    case Sound::Bird: {
      Synth s = synth(.8);
      for (int i = 0; i < 3; i++) s.tone({.from = 2500 + i * 130., .to = 1750, .gain = 1, .start = i * .15, .env = {.008, .02, .035}, .slide = .05, .vibrato = .05, .vibratoRate = 42}).noise({.from = 3600, .to = 2600, .q = 2, .gain = .35, .start = i * .15, .env = {.008, .02, .03}});
      return s.finish(.4);
    }
    case Sound::Wraith: return synth(1.7).tone({.from = 340, .to = 215, .gain = .8, .env = {.3, .4, .28}, .slide = .6, .vibrato = .035, .vibratoRate = 5.5}).tone({.from = 505, .to = 322, .gain = .4, .env = {.34, .36, .26}, .slide = .6, .vibrato = .04, .vibratoRate = 4.7}).noise({.from = 900, .to = 520, .q = 2.6, .gain = 1, .env = {.3, .4, .25}, .slide = .5}).echo(.11, .4, .35).finish(.55);
    case Sound::Crab: return synth(.5).grains({.count = 9, .seconds = .26, .low = 700, .high = 1700, .grain = .012, .gain = 1, .q = 5, .skew = 1}).tone({.from = 170, .to = 120, .gain = .4, .env = {.004, .05, .05}, .wave = Wave::Square}).finish(.55);
    case Sound::Wisp: return synth(1.1).tone({.from = 1180, .to = 890, .gain = .7, .env = {.1, .15, .2}, .slide = .3, .vibrato = .03, .vibratoRate = 8}).tone({.from = 1770, .to = 1340, .gain = .4, .env = {.12, .12, .18}, .slide = .3}).echo(.09, .45, .4).finish(.4);
    case Sound::Flap: {
      Synth s = synth(.7);
      for (int i = 0; i < 5; i++) s.noise({.from = 1500, .to = 700, .q = .8, .gain = 1 - i * .14, .start = i * .095, .env = {.012, 0, .03}});
      return s.finish(.5);
    }
    case Sound::Flop: return synth(.25).noise({.from = 1300, .to = 500, .gain = 1, .env = {.002, 0, .035}}).tone({.from = 220, .to = 130, .gain = .5, .env = {.002, 0, .04}}).finish(.6);
    case Sound::Dash: return synth(.7).noise({.from = 400, .to = 3000, .q = 1.4, .gain = 1, .env = {.08, .05, .13}, .slide = .2}).tone({.from = 420, .to = 180, .gain = .3, .env = {.05, .05, .14}, .slide = .2}).finish(.7);
    case Sound::Spit: return synth(.45).tone({.from = 950, .to = 280, .gain = .9, .env = {.003, .02, .08}, .slide = .09}).noise({.from = 2600, .to = 900, .q = 1, .gain = .7, .env = {.003, .02, .07}, .slide = .08}).finish(.65);
    // 道具與環境
    case Sound::Fizz: return synth(.8).noise({.from = 5200, .to = 3000, .q = .6, .gain = 1, .env = {.004, .1, .16}, .slide = .3}).finish(.5);
    case Sound::BowDraw: return synth(.6).grains({.count = 24, .seconds = .42, .low = 300, .high = 900, .grain = .01, .gain = 1, .q = 6, .skew = 1}).finish(.35);
    case Sound::BowShoot: return synth(.4).pluck(147, 1, .25, .8).noise({.from = 900, .to = 3400, .q = 1.2, .gain = .6, .env = {.004, 0, .05}, .slide = .05}).finish(.65);
    case Sound::ArrowHit: return synth(.25).tone({.from = 420, .to = 190, .gain = 1, .env = {.0008, 0, .03}, .slide = .015}).noise({.from = 2800, .to = 1400, .gain = .6, .env = {.0006, 0, .012}}).finish(.7);
    case Sound::Fuse: return synth(3).noise({.from = 5400, .to = 6800, .q = .7, .gain = 1, .env = {.03, 2.6, .1}, .slide = 2, .flutter = .5, .flutterRate = 27}).grains({.count = 90, .seconds = 2.7, .low = 3000, .high = 8000, .grain = .004, .gain = .8, .skew = 1}).finish(.4);
    case Sound::Boom: return synth(2.2).tone({.from = 130, .to = 34, .gain = 1.4, .env = {.002, .05, .32}, .slide = .1, .drive = .8}).noise({.from = 3200, .to = 180, .q = .6, .gain = 1.3, .env = {.001, .04, .3}, .mode = Mode::Low, .slide = .16}).grains({.count = 46, .seconds = .9, .low = 500, .high = 3200, .grain = .014, .gain = .4}).finish(1);
    case Sound::Launch: return synth(1.2).noise({.from = 700, .to = 3800, .q = 1.6, .gain = 1, .env = {.03, .5, .2}, .slide = .6}).tone({.from = 480, .to = 2100, .gain = .4, .env = {.05, .5, .16}, .slide = .7}).finish(.6);
    case Sound::Burst: return synth(2).tone({.from = 170, .to = 50, .gain = 1, .env = {.001, .02, .18}, .slide = .07}).noise({.from = 2600, .to = 420, .q = .6, .gain = .9, .env = {.001, .02, .16}, .mode = Mode::Low}).grains({.count = 90, .seconds = 1.3, .start = .12, .low = 2400, .high = 8200, .grain = .006, .gain = .5, .skew = 1.2}).finish(.9);
    case Sound::Lantern: return synth(1.4).noise({.from = 500, .to = 900, .q = .8, .gain = .8, .env = {.12, .2, .22}}).bell(noteFrequency(15), .3, .7, .1, .2).bell(noteFrequency(17), .25, .7, .34, .2).finish(.5);
    case Sound::Row: return synth(.8).noise({.from = 1000, .to = 480, .q = .7, .gain = 1, .env = {.1, .06, .15}, .flutter = .3, .flutterRate = 9}).tone({.from = 190, .to = 150, .gain = .25, .start = .05, .env = {.004, 0, .04}, .wave = Wave::Triangle}).finish(.55);
    case Sound::Plop: return synth(.35).tone({.from = 260, .to = 820, .gain = 1, .env = {.003, 0, .05}, .slide = .04}).noise({.from = 1600, .to = 800, .gain = .3, .env = {.002, 0, .04}}).finish(.6);
    case Sound::Bite: return synth(.5).tone({.from = 340, .to = 900, .gain = 1, .env = {.003, 0, .05}, .slide = .04}).tone({.from = 300, .to = 760, .gain = .8, .start = .13, .env = {.003, 0, .05}, .slide = .04}).noise({.from = 1800, .to = 800, .gain = .5, .env = {.004, .02, .1}}).finish(.8);
    case Sound::Reel: {
      Synth s = synth(.6);
      for (int i = 0; i < 12; i++) s.tone({.from = 1700, .to = 1300, .gain = .8, .start = i * .032, .env = {.0006, 0, .006}});
      return s.finish(.45);
    }
    case Sound::DoorOpen: return synth(.6).tone({.from = 240, .to = 330, .gain = .5, .env = {.03, .1, .06}, .wave = Wave::Saw, .slide = .12, .vibrato = .05, .vibratoRate = 28}).tone({.from = 290, .to = 190, .gain = 1, .env = {.001, 0, .03}}).finish(.55);
    case Sound::DoorClose: return synth(.4).tone({.from = 220, .to = 120, .gain = 1, .env = {.001, 0, .05}, .slide = .02}).noise({.from = 1600, .to = 700, .gain = .7, .env = {.001, 0, .02}}).finish(.65);
    case Sound::ChestOpen: return synth(.6).tone({.from = 180, .to = 270, .gain = .5, .env = {.03, .08, .08}, .wave = Wave::Saw, .slide = .12, .vibrato = .04, .vibratoRate = 24}).tone({.from = 340, .to = 260, .gain = .9, .env = {.001, 0, .03}}).finish(.55);
    case Sound::ChestClose: return synth(.4).tone({.from = 200, .to = 110, .gain = 1, .env = {.001, 0, .06}, .slide = .02}).noise({.from = 1300, .to = 600, .gain = .6, .env = {.001, 0, .02}}).finish(.65);
    case Sound::Kindle: return synth(.9).noise({.from = 500, .to = 1300, .q = .7, .gain = 1, .env = {.05, .1, .18}, .slide = .2}).grains({.count = 24, .seconds = .6, .low = 1500, .high = 5000, .grain = .005, .gain = .6, .skew = 1}).finish(.6);
    case Sound::Crystal: return arpeggio({15, 17, 19}, .07, .9);
    case Sound::Beacon: {  // 燈塔亮起：由低到高的長琶音加上鐘聲
      Synth s = synth(6);
      const int melody[] = {5, 7, 8, 10, 12, 13, 15, 17, 20};
      for (int i = 0; i < 9; i++) s.pluck(noteFrequency(melody[i]), .8, 3.4, .55, i * .15);
      s.bell(noteFrequency(10), .9, 2.4, 1.35, .3).bell(noteFrequency(15), .6, 2.2, 1.35, .3);
      s.tone({.from = noteFrequency(0), .to = noteFrequency(0), .gain = .5, .env = {.8, 1.6, .9}}).tone({.from = noteFrequency(3), .to = noteFrequency(3), .gain = .35, .env = {.9, 1.5, .9}});
      return s.echo(.23, .42, .3).finish(.85);
    }
    case Sound::Thunder: return synth(3.6).noise({.from = 900, .to = 110, .q = .6, .gain = 1, .env = {.02, .3, .8}, .mode = Mode::Low, .slide = .5, .flutter = .5, .flutterRate = 5}).tone({.from = 70, .to = 32, .gain = .7, .env = {.05, .3, .7}, .slide = .6}).finish(.85);
    case Sound::Switch: return synth(.16).tone({.from = 520, .to = 330, .gain = 1, .env = {.0006, 0, .02}, .slide = .01}).noise({.from = 2600, .to = 1500, .gain = .6, .env = {.0005, 0, .009}}).tone({.from = 210, .to = 160, .gain = .5, .start = .012, .env = {.001, 0, .02}}).finish(.5);
    case Sound::PistonOut: return synth(.45).noise({.from = 500, .to = 1900, .q = .9, .gain = .9, .env = {.006, .05, .05}, .slide = .09}).tone({.from = 120, .to = 200, .gain = .8, .env = {.004, .06, .04}, .wave = Wave::Triangle, .slide = .1}).tone({.from = 160, .to = 82, .gain = 1, .start = .13, .env = {.001, 0, .05}, .slide = .02}).noise({.from = 1300, .to = 600, .gain = .7, .start = .13, .env = {.001, 0, .025}}).finish(.62);
    case Sound::PistonIn: return synth(.45).noise({.from = 1800, .to = 480, .q = .9, .gain = .9, .env = {.006, .05, .05}, .slide = .1}).tone({.from = 190, .to = 110, .gain = .8, .env = {.004, .06, .04}, .wave = Wave::Triangle, .slide = .1}).tone({.from = 130, .to = 74, .gain = 1, .start = .13, .env = {.001, 0, .05}, .slide = .02}).finish(.58);
    case Sound::Dispense: return synth(.4).tone({.from = 300, .to = 140, .gain = 1, .env = {.001, 0, .05}, .slide = .03}).noise({.from = 1100, .to = 2600, .q = .9, .gain = .9, .env = {.003, .01, .05}, .slide = .05}).finish(.6);
    case Sound::Empty: return synth(.2).tone({.from = 760, .to = 700, .gain = 1, .env = {.0006, 0, .018}}).tone({.from = 620, .to = 570, .gain = .8, .start = .05, .env = {.0006, 0, .02}}).finish(.4);
    case Sound::Count: break;
  }
  return {0};
}

}  // namespace fy
