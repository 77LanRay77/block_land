// 方嶼 — 音效名稱
#pragma once

#include "core/Math.h"

namespace fy {

enum class Sound : u8 {
  // 介面
  Click, Open, Close, Craft, Quest, Page, Refuse,
  // 玩家
  Hurt, Death, Swing, Hit, HitFoe, Eat, Drink, Pickup, Pop, ToolBreak, Till, Pour, Splash, Swim, Sleep,
  // 生物
  Deer, Boar, Bear, Bird, Wraith, Crab, Wisp, Flap, Flop, Dash, Spit,
  // 道具與環境
  Fizz, BowDraw, BowShoot, ArrowHit, Fuse, Boom, Launch, Burst, Lantern, Row, Plop, Bite, Reel,
  DoorOpen, DoorClose, ChestOpen, ChestClose, Kindle, Crystal, Beacon, Thunder,
  // 機關
  Switch, PistonOut, PistonIn, Dispense, Empty,
  Count
};

// 每種材質都有這四個動作的聲音
enum class BlockSound : u8 { Step, Dig, Break, Place, Count };

// 旋律與音磚用的樂器：古箏、竹笛、小鐘琴
enum class Instrument : u8 { Zither, Flute, Bell, Count };

struct SoundOptions {
  double volume = 1;
  double pitch = 1;
  double range = 28;  // 傳多遠（格）
};

}  // namespace fy
