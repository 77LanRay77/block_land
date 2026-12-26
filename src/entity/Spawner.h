// 方嶼 — 自然生成：動物、魚群與夜裡的怪物
#pragma once

#include "core/Random.h"
#include "world/Chunk.h"

#include <optional>
#include <string>

namespace fy {

class Level;

class Spawner {
 public:
  explicit Spawner(Level& level) : level_(level) {}
  void update(double dt);
  void populate();  // 剛進入世界時，先讓周圍有些生氣

 private:
  struct Census {  // 目前附近有多少生物
    int animals = 0, turtles = 0, fish = 0, monsters = 0;
  };
  struct Ground {
    int y = 0;
    BlockId block = 0;
    bool wet = false;
  };
  struct Spot {
    int x, z;
  };

  Census count() const;
  std::optional<Spot> randomSpot(double nearest, double farthest);
  Ground groundAt(int x, int z) const;
  void spawnAnimals(const Census& c, bool first);
  void spawnFish(const Census& c, bool first);
  void spawnMonsters(const Census& c);
  void herd(const std::string& kind, int x, int y, int z);

  Level& level_;
  double wait_ = 1;
};

}  // namespace fy
