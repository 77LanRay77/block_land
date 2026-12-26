#include "audio/AudioEngine.h"

#include <array>
#include <mutex>
#include <random>
#include <vector>

#include "audio/AudioDevice.h"
#include "audio/Composer.h"
#include "audio/SoundBank.h"

namespace fy {

namespace {

constexpr int kVoices = 56;
constexpr int kBlock = 128;  // 每 128 個取樣更新一次音量與方位

struct Stereo {
  float l = 0, r = 0;
};

Stereo panned(double gain, double pan) {  // pan：−1 左、1 右
  const double a = (std::clamp(pan, -1.0, 1.0) + 1) * kPi / 4;
  return {static_cast<float>(gain * std::cos(a) * 1.2), static_cast<float>(gain * std::sin(a) * 1.2)};
}

// 殘響：四個梳狀濾波器加兩個全通濾波器
class Reverb {
 public:
  explicit Reverb(int spread) {
    constexpr int kCombs[] = {1687, 1601, 2053, 2251}, kAllpasses[] = {347, 113};
    for (int i = 0; i < 4; i++) combs_[static_cast<std::size_t>(i)].line.resize(static_cast<std::size_t>(kCombs[i] + spread));
    for (int i = 0; i < 2; i++) allpasses_[static_cast<std::size_t>(i)].line.resize(static_cast<std::size_t>(kAllpasses[i] + spread));
  }
  float run(float in) {
    float out = 0;
    for (Comb& c : combs_) {
      const float v = c.line[c.at];
      c.damped += (v - c.damped) * .55f;
      c.line[c.at] = in + c.damped * .84f;
      c.at = (c.at + 1) % c.line.size();
      out += v;
    }
    out *= .25f;
    for (Allpass& a : allpasses_) {
      const float v = a.line[a.at], w = out + v * .5f;
      a.line[a.at] = w;
      out = v - w * .5f;
      a.at = (a.at + 1) % a.line.size();
    }
    return out;
  }

 private:
  struct Comb {
    std::vector<float> line;
    std::size_t at = 0;
    float damped = 0;
  };
  struct Allpass {
    std::vector<float> line;
    std::size_t at = 0;
  };
  std::array<Comb, 4> combs_;
  std::array<Allpass, 2> allpasses_;
};

// 一階低通，成本很低
struct OnePole {
  float state = 0;
  float low(float in, float k) { return state += (in - state) * k; }
  float high(float in, float k) { return in - low(in, k); }
};

float poleOf(double frequency) { return static_cast<float>(1 - std::exp(-kTau * frequency / kSampleRate)); }

// 持續的環境聲：雨、風、浪、蟲鳴與洞穴低鳴
class AmbienceSynth {
 public:
  explicit AmbienceSynth(u32 seed) : random_(seed) {}

  void setTarget(const Ambience& a, bool paused) {
    target_ = a;
    paused_ = paused;
  }

  void beginBlock(double dt) {
    time_ += dt;
    const double k = approach(1.6, dt), on = paused_ ? .25 : 1;
    auto follow = [&](double& v, double to) { v += (to * on - v) * k; };
    follow(now_.rain, target_.rain);
    follow(now_.wind, target_.wind);
    follow(now_.waves, target_.waves);
    follow(now_.cave, target_.cave);
    follow(now_.crickets, target_.crickets);
    // 風的強弱與音色緩慢起伏
    gust_ += (random_.range(-1, 1) * .6 - gust_) * dt * .9;
    const double sway = std::sin(time_ * .23) * .5 + std::sin(time_ * .61 + 1) * .3 + gust_ * 2;
    windGain_ = static_cast<float>(now_.wind * (.6 + sway * .35) * .5);
    windLow_ = poleOf(420 + sway * 180);
    windHigh_ = poleOf(150 + sway * 40);
    rainGain_ = static_cast<float>(now_.rain * .16);
    for (int i = 0; i < 2; i++) {  // 兩道錯開的浪
      const double phase = std::fmod(time_ / (8.5 + i * 2.7) + i * .43, 1.0);
      const double swell = phase < .35 ? smooth(0, 1, phase / .35) : std::pow(1 - (phase - .35) / .65, 1.8);
      waveGain_[i] = static_cast<float>(now_.waves * swell * .55);
      waveLow_[i] = poleOf(260 + swell * 1100);
    }
    caveGain_ = static_cast<float>(now_.cave * (.055 + .02 * std::sin(time_ * .31)));
    cricketGain_ = static_cast<float>(now_.crickets * .036);
  }

  Stereo next() {
    Stereo out;
    const float a = noise(), b = noise();
    if (rainGain_ > 1e-4f) {
      out.l += rainHigh_[0].high(rainLow_[0].low(a, .55f), .09f) * rainGain_;
      out.r += rainHigh_[1].high(rainLow_[1].low(b, .55f), .09f) * rainGain_;
      if (dropLeft_ <= 0 && fast() < 0x00140000u * now_.rain) {  // 偶爾一滴較清楚的雨
        dropLeft_ = 700;
        dropStep_ = static_cast<float>(random_.range(1100, 3400) * kTau / kSampleRate);
        dropPan_ = static_cast<float>(random_.next());
      }
      if (dropLeft_ > 0) {
        dropLeft_--;
        const float v = std::sin(dropStep_ * (700 - dropLeft_)) * std::exp(-(700 - dropLeft_) * .008f) * rainGain_ * .8f;
        out.l += v * (1 - dropPan_);
        out.r += v * dropPan_;
      }
    }
    if (windGain_ > 1e-4f) {
      out.l += windH_[0].high(windL2_[0].low(windL_[0].low(a, windLow_), windLow_), windHigh_) * windGain_ * 3;
      out.r += windH_[1].high(windL2_[1].low(windL_[1].low(b, windLow_), windLow_), windHigh_) * windGain_ * 3;
    }
    if (waveGain_[0] + waveGain_[1] > 1e-4f) {
      const float w0 = waveL_[0].low(a, waveLow_[0]) * waveGain_[0], w1 = waveL_[1].low(b, waveLow_[1]) * waveGain_[1];
      out.l += w0 + w1 * .35f;
      out.r += w1 + w0 * .35f;
    }
    if (caveGain_ > 1e-4f) {
      caveA_ += 55 / kSampleRate;
      caveB_ += 82.6 / kSampleRate;
      caveA_ -= std::floor(caveA_);
      caveB_ -= std::floor(caveB_);
      const auto s = static_cast<float>(std::sin(caveA_ * kTau)), t = static_cast<float>(std::sin(caveB_ * kTau));
      const float air = caveL_.low(a, .012f) * 4;
      out.l += (s + t * .4f + air) * caveGain_;
      out.r += (s + t * .5f + air) * caveGain_;
    }
    if (cricketGain_ > 1e-5f) {
      cricket_ += 1 / kSampleRate;
      if (cricket_ > 240) cricket_ -= 240;
      auto chirp = [&](double rate, double frequency, double pulse, double offset) {
        const double phase = (cricket_ + offset) * rate, p = phase - std::floor(phase);
        if (p > .42) return 0.f;
        const double gate = std::max(0.0, std::sin((cricket_ + offset) * pulse * kTau));
        return static_cast<float>(std::sin(cricket_ * frequency * kTau) * gate * gate * std::sin(p / .42 * kPi));
      };
      const float left = chirp(1.3, 4300, 24, 0), right = chirp(1.05, 4850, 28, 3.1), far = chirp(.7, 3900, 21, 7.7) * .6f;
      out.l += (left + right * .15f + far) * cricketGain_;
      out.r += (right + left * .15f + far) * cricketGain_;
    }
    return out;
  }

 private:
  u32 fast() {
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    return state_ ^= state_ << 5;
  }
  float noise() { return static_cast<float>(static_cast<i32>(fast())) * (1.f / 2147483648.f); }

  Random random_;
  u32 state_ = 0x9E3779B9u;
  Ambience target_, now_;
  bool paused_ = false;
  double time_ = 0, gust_ = 0, caveA_ = 0, caveB_ = 0, cricket_ = 0;
  float windGain_ = 0, windLow_ = 0, windHigh_ = 0, rainGain_ = 0, caveGain_ = 0, cricketGain_ = 0;
  float waveGain_[2] = {}, waveLow_[2] = {};
  OnePole rainLow_[2], rainHigh_[2], windL_[2], windL2_[2], windH_[2], waveL_[2], caveL_;
  int dropLeft_ = 0;
  float dropStep_ = 0, dropPan_ = 0;
};

}  // namespace

struct AudioEngine::Impl {
  enum class Bus : u8 { Effect, Music, Nature };
  struct Voice {
    const Clip* clip = nullptr;
    double pos = 0, step = 1;    // 播放位置與速度
    double volume = 1, range = 28, pan = 0;
    bool spatial = false;        // 是否依照位置決定音量與方位
    Vec3 at;
    Bus bus = Bus::Effect;
    Stereo gain;                 // 目前音量，逐區塊平滑過渡
    bool fresh = true;
  };

  std::shared_ptr<SoundBank> bank;
  Random random{0xA0D10u};  // 只在主執行緒使用（挑選變化）
  Random audioRandom{0x5EA5u};
  Composer composer{static_cast<u32>(std::random_device{}())};
  AmbienceSynth ambience{77};
  Reverb reverbLeft{0}, reverbRight{29};
  OnePole muffle[4];

  // 主執行緒寫、音訊執行緒讀，以互斥鎖保護
  std::mutex mutex;
  std::vector<Voice> queued;
  Vec3 ear;
  double yaw = 0;
  Ambience ambienceTarget;
  MusicMood mood = MusicMood::Silent;
  AudioVolumes volumes;
  bool paused = false;

  // 只有音訊執行緒使用
  std::vector<Voice> incoming;
  std::array<Voice, kVoices> voices;
  Vec3 earNow;
  double yawNow = 0;
  Ambience ambienceNow;
  AudioVolumes volumesNow;
  MusicMood moodNow = MusicMood::Silent;
  bool pausedNow = false;
  double underwater = 0, cave = 0, masterGain = 0, birdWait = 4, dripWait = 3;

  std::unique_ptr<AudioDevice> device;  // 最後建立、最先關閉

  void enqueue(Voice v) {
    if (!v.clip || v.volume <= 0) return;
    std::lock_guard lock(mutex);
    if (queued.size() < 64) queued.push_back(v);
  }

  void start(const Voice& v) {
    Voice* slot = nullptr;
    for (Voice& s : voices)
      if (!s.clip) {
        slot = &s;
        break;
      }
    if (!slot)  // 沒有空位時取代最小聲的
      slot = &*std::min_element(voices.begin(), voices.end(), [](const Voice& a, const Voice& b) { return a.gain.l + a.gain.r < b.gain.l + b.gain.r; });
    *slot = v;
  }

  void sync() {  // 拿不到鎖就沿用上一次的狀態，不讓聲音中斷
    if (!mutex.try_lock()) return;
    incoming.swap(queued);
    earNow = ear;
    yawNow = yaw;
    ambienceNow = ambienceTarget;
    volumesNow = volumes;
    moodNow = mood;
    pausedNow = paused;
    mutex.unlock();
    for (const Voice& v : incoming) start(v);
    incoming.clear();
  }

  Stereo gainOf(const Voice& v) const {
    const double bus = v.bus == Bus::Music ? volumesNow.music : v.bus == Bus::Nature ? volumesNow.ambience : volumesNow.effects;
    if (!v.spatial) return panned(v.volume * bus, v.pan);
    const Vec3 d = v.at - earNow;
    const double distance = d.length();
    const double fade = std::max(0.0, 1 - distance / v.range), loud = fade * fade * v.volume * bus;
    if (loud <= 0) return {};
    const Vec3 right = rightOf(yawNow);
    const double side = distance < .5 ? 0 : (d.x * right.x + d.z * right.z) / distance;
    return panned(loud, side * std::min(1.0, distance / 3) * .8);
  }

  // 環境中偶爾出現的鳥叫與水滴
  void sprinkle(double dt) {
    auto sprinkleOne = [&](double& wait, double amount, SoundBank::Nature kind, double gap, double volume) {
      if (amount < .15 || pausedNow) return;
      wait -= dt * amount;
      if (wait > 0) return;
      wait = audioRandom.range(gap * .4, gap * 1.6);
      Voice v;
      v.clip = bank->nature(kind, audioRandom.below(SoundBank::kNatureVariants));
      v.volume = volume * audioRandom.range(.4, 1) * amount;
      v.step = audioRandom.range(.9, 1.1);
      v.pan = audioRandom.range(-.9, .9);
      v.bus = Bus::Nature;
      if (v.clip) start(v);
    };
    sprinkleOne(birdWait, ambienceNow.birds, SoundBank::Nature::Songbird, 3.4, .2);
    sprinkleOne(dripWait, ambienceNow.cave, SoundBank::Nature::Drip, 4.5, .2);
  }

  void renderBlock(float* out, int frames) {
    const double dt = frames / kSampleRate;
    composer.setMood(moodNow);
    composer.advance(dt, [&](const NoteEvent& n) {
      Voice v;
      v.clip = bank->note(n.instrument, n.note);
      v.volume = n.volume;
      v.pan = n.pan;
      v.pos = -n.delay * kSampleRate;
      v.bus = Bus::Music;
      if (v.clip) start(v);
    });
    sprinkle(dt);
    ambience.setTarget(ambienceNow, pausedNow);
    ambience.beginBlock(dt);
    underwater += ((ambienceNow.underwater ? 1 : 0) - underwater) * approach(7, dt);
    cave += (ambienceNow.cave - cave) * approach(1.5, dt);
    const double masterBefore = masterGain;
    masterGain += (volumesNow.master - masterGain) * approach(12, dt);

    std::array<Stereo, kBlock> effects{}, music{}, nature{};
    for (Voice& v : voices) {
      if (!v.clip) continue;
      const Stereo target = gainOf(v), from = v.fresh ? target : v.gain;
      v.fresh = false;
      auto& bus = v.bus == Bus::Music ? music : v.bus == Bus::Nature ? nature : effects;
      const float dl = (target.l - from.l) / static_cast<float>(frames), dr = (target.r - from.r) / static_cast<float>(frames);
      float l = from.l, r = from.r;
      const Clip& clip = *v.clip;
      const auto last = static_cast<double>(clip.size()) - 1;
      for (int i = 0; i < frames; i++, l += dl, r += dr, v.pos += v.step) {
        if (v.pos < 0) continue;
        if (v.pos >= last) {
          v.clip = nullptr;
          break;
        }
        const auto at = static_cast<std::size_t>(v.pos);
        const float t = static_cast<float>(v.pos - static_cast<double>(at)), s = clip[at] + (clip[at + 1] - clip[at]) * t;
        bus[static_cast<std::size_t>(i)].l += s * l;
        bus[static_cast<std::size_t>(i)].r += s * r;
      }
      v.gain = target;
    }

    const auto wet = static_cast<float>(.07 + cave * .4), ambient = static_cast<float>(volumesNow.ambience);
    const float dull = poleOf(mix(20000, 480, underwater));
    for (int i = 0; i < frames; i++) {
      const auto k = static_cast<std::size_t>(i);
      const Stereo a = ambience.next();
      Stereo dry{effects[k].l + nature[k].l + a.l * ambient, effects[k].r + nature[k].r + a.r * ambient};
      if (underwater > .01) {  // 水裡聽起來悶悶的
        dry.l = muffle[1].low(muffle[0].low(dry.l, dull), dull);
        dry.r = muffle[3].low(muffle[2].low(dry.r, dull), dull);
      }
      const float sendL = (effects[k].l + nature[k].l) * wet + music[k].l * .32f, sendR = (effects[k].r + nature[k].r) * wet + music[k].r * .32f;
      const float gain = static_cast<float>(mix(masterBefore, masterGain, static_cast<double>(i) / frames));
      // 柔性限幅，許多聲音疊在一起時不會爆音
      out[i * 2] = std::tanh((dry.l + music[k].l + reverbLeft.run(sendL)) * gain);
      out[i * 2 + 1] = std::tanh((dry.r + music[k].r + reverbRight.run(sendR)) * gain);
    }
  }

  void render(float* out, int frames) {
    sync();
    for (int done = 0; done < frames; done += kBlock) renderBlock(out + done * 2, std::min(kBlock, frames - done));
  }
};

AudioEngine::AudioEngine(ThreadPool& pool, Output output) : impl_(std::make_unique<Impl>()) {
  impl_->bank = SoundBank::create(pool);
  if (output == Output::Device) impl_->device = std::make_unique<AudioDevice>([impl = impl_.get()](float* out, int frames) { impl->render(out, frames); });
}

AudioEngine::~AudioEngine() { impl_->device.reset(); }

void AudioEngine::play(Sound s, const SoundOptions& o) {
  Impl::Voice v;
  v.clip = impl_->bank->sound(s);
  v.volume = o.volume;
  v.step = o.pitch;
  impl_->enqueue(v);
}

void AudioEngine::playAt(Sound s, const Vec3& at, const SoundOptions& o) {
  Impl::Voice v;
  v.clip = impl_->bank->sound(s);
  v.volume = o.volume;
  v.step = o.pitch;
  v.range = o.range;
  v.at = at;
  v.spatial = true;
  impl_->enqueue(v);
}

void AudioEngine::playNote(Instrument instrument, int note, const Vec3& at, const SoundOptions& o) {
  Impl::Voice v;
  v.clip = impl_->bank->note(instrument, std::clamp(note, 0, SoundBank::kNotes - 1));
  v.volume = o.volume;
  v.step = o.pitch;
  v.range = o.range;
  v.at = at;
  v.spatial = true;
  impl_->enqueue(v);
}

void AudioEngine::playBlock(BlockSound action, SoundType material, const Vec3& at, const SoundOptions& o) {
  Impl::Voice v;
  v.clip = impl_->bank->block(action, material, impl_->random.below(SoundBank::kVariants));
  v.volume = o.volume;
  v.step = o.pitch;
  v.range = o.range;
  v.at = at;
  v.spatial = true;
  impl_->enqueue(v);
}

void AudioEngine::setListener(const Vec3& pos, double yaw) {
  std::lock_guard lock(impl_->mutex);
  impl_->ear = pos;
  impl_->yaw = yaw;
}

void AudioEngine::setAmbience(const Ambience& a) {
  std::lock_guard lock(impl_->mutex);
  impl_->ambienceTarget = a;
}

void AudioEngine::setMusic(MusicMood mood) {
  std::lock_guard lock(impl_->mutex);
  impl_->mood = mood;
}

void AudioEngine::setVolumes(const AudioVolumes& v) {
  std::lock_guard lock(impl_->mutex);
  impl_->volumes = v;
}

void AudioEngine::setPaused(bool paused) {
  std::lock_guard lock(impl_->mutex);
  impl_->paused = paused;
}

void AudioEngine::render(float* interleavedStereo, int frames) { impl_->render(interleavedStereo, frames); }

}  // namespace fy
