// 方嶼 — 音訊引擎：所有聲音都在啟動時由程式合成，沒有任何音檔
#pragma once

#include <memory>

#include "audio/Sound.h"
#include "world/Block.h"

namespace fy {

class ThreadPool;

// 環境音的強弱，每幀更新；引擎會自行平滑過渡
struct Ambience {
  double rain = 0, wind = 0, waves = 0, cave = 0, birds = 0, crickets = 0;
  bool underwater = false;
};

enum class MusicMood : u8 { Silent, Title, Day, Night, Cave };

struct AudioVolumes {
  double master = .8, effects = 1, music = .55, ambience = .8;
};

class AudioEngine {
 public:
  enum class Output { Device, Silent };  // Silent：自動測試用，不開啟音效裝置

  AudioEngine(ThreadPool& pool, Output output);
  ~AudioEngine();
  AudioEngine(const AudioEngine&) = delete;
  AudioEngine& operator=(const AudioEngine&) = delete;

  void play(Sound s, const SoundOptions& o = {});
  void playAt(Sound s, const Vec3& at, const SoundOptions& o = {});
  void playBlock(BlockSound action, SoundType material, const Vec3& at, const SoundOptions& o = {});
  void playNote(Instrument instrument, int note, const Vec3& at, const SoundOptions& o = {});  // 五聲音階，note 由低到高

  void setListener(const Vec3& pos, double yaw);
  void setAmbience(const Ambience& a);
  void setMusic(MusicMood mood);
  void setVolumes(const AudioVolumes& v);
  void setPaused(bool paused);  // 暫停時讓環境音淡出

  // 不經過音效裝置，直接取得混音結果（測試用）
  void render(float* interleavedStereo, int frames);

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace fy
