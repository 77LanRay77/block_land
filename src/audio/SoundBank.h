// 方嶼 — 音效庫：在背景合成所有音效，完成一個就能播放一個
#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <mutex>

#include "audio/Sound.h"
#include "audio/Synth.h"
#include "world/Block.h"

namespace fy {

class ThreadPool;

class SoundBank {
 public:
  static constexpr int kVariants = 3;       // 方塊聲音的變化數，避免聽起來重複
  static constexpr int kMaterials = static_cast<int>(SoundType::Water) + 1;
  static constexpr int kNotes = 24;         // 樂器音階數
  enum class Instrument : u8 { Zither, Flute, Bell, Count };
  enum class Nature : u8 { Songbird, Drip, Count };  // 環境裡偶爾出現的聲音
  static constexpr int kNatureVariants = 6;

  static std::shared_ptr<SoundBank> create(ThreadPool& pool);

  // 還沒合成好時回傳 nullptr
  const Clip* sound(Sound s) const { return sounds_[static_cast<std::size_t>(s)].load(std::memory_order_acquire); }
  const Clip* block(BlockSound action, SoundType material, int variant) const { return blocks_[blockSlot(action, material, variant)].load(std::memory_order_acquire); }
  const Clip* note(Instrument i, int note) const { return notes_[static_cast<std::size_t>(i)][static_cast<std::size_t>(note)].load(std::memory_order_acquire); }
  const Clip* nature(Nature n, int variant) const { return nature_[static_cast<std::size_t>(n)][static_cast<std::size_t>(variant)].load(std::memory_order_acquire); }
  static double noteFrequency(int note);    // 宮商角徵羽五聲音階

  static Clip make(Sound s);
  static Clip makeBlock(BlockSound action, SoundType material, int variant);
  static Clip makeNote(Instrument i, int note);
  static Clip makeNature(Nature n, int variant);

 private:
  using Slot = std::atomic<const Clip*>;
  static std::size_t blockSlot(BlockSound action, SoundType material, int variant) { return static_cast<std::size_t>((static_cast<int>(material) * static_cast<int>(BlockSound::Count) + static_cast<int>(action)) * kVariants + variant); }
  void store(Slot& slot, Clip clip);

  std::array<Slot, static_cast<std::size_t>(Sound::Count)> sounds_{};
  std::array<Slot, static_cast<std::size_t>(kMaterials * static_cast<int>(BlockSound::Count) * kVariants)> blocks_{};
  std::array<std::array<Slot, kNotes>, static_cast<std::size_t>(Instrument::Count)> notes_{};
  std::array<std::array<Slot, kNatureVariants>, static_cast<std::size_t>(Nature::Count)> nature_{};
  std::mutex mutex_;
  std::vector<std::unique_ptr<Clip>> clips_;
};

}  // namespace fy
