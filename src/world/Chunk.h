// 方嶼 — 區塊：16×16×160 的方塊柱
#pragma once

#include <array>
#include <memory>
#include <vector>

#include "world/Block.h"

namespace fy {

inline constexpr int kChunkSize = 16;
inline constexpr int kWorldHeight = 160;
inline constexpr int kSeaLevel = 48;  // 最上層水方塊的 y
inline constexpr int kSections = kWorldHeight / 16;
inline constexpr int kChunkVolume = 16 * 16 * kWorldHeight;

enum class Biome : u8 { Ocean, Beach, Meadow, Camphor, Bamboo, Tea, Cypress, Cherry, Silver, Alpine, Snow, Basalt, Gorge, River };
const char* biomeName(Biome b);

struct ChunkPos {
  int x = 0, z = 0;
  auto operator<=>(const ChunkPos&) const = default;
  static ChunkPos of(int blockX, int blockZ) { return {blockX >> 4, blockZ >> 4}; }
  u64 key() const { return static_cast<u64>(static_cast<u32>(x)) << 32 | static_cast<u32>(z); }
};

inline int blockIndex(int x, int y, int z) { return y << 8 | (z & 15) << 4 | (x & 15); }

// 地形產生器的輸出
struct ChunkData {
  std::vector<BlockId> blocks = std::vector<BlockId>(kChunkVolume);
  std::array<u16, 256> grassTint{}, foliageTint{};  // RGB565
  std::array<Biome, 256> biome{};
};

// 一段 16³ 的頂點資料；四個串流：實心、鏤空、近景細節、水
struct MeshData {
  std::vector<u32> vertices;  // 每個頂點 3 個 u32
  std::array<int, 4> quads{};
  bool skyLit = false;
};

// 由渲染器保管的 GPU 物件
struct GpuMesh {
  unsigned vao = 0, vbo = 0;
  std::array<int, 4> quads{};
  std::array<int, 4> firstQuad{};
  bool skyLit = false;
};

class Chunk {
 public:
  enum class State : u8 { Empty, Generating, Generated, Meshing, Live };

  explicit Chunk(ChunkPos p, u64 ticket) : pos(p), ticket(ticket) {}

  const ChunkPos pos;
  const u64 ticket;  // 用來丟棄已卸載區塊的背景結果
  State state = State::Empty;
  u32 version = 0;   // 每次改動方塊就加一
  std::unique_ptr<ChunkData> data;
  std::vector<u8> light;  // 高 4 位元天光、低 4 位元方塊光；空的代表尚未計算
  std::array<GpuMesh, kSections> meshes{};
  u16 dirtySections = 0, urgentSections = 0;

  bool hasBlocks() const { return data != nullptr; }
  bool hasLight() const { return !light.empty(); }
  BlockId block(int index) const { return data->blocks[static_cast<std::size_t>(index)]; }
};

}  // namespace fy
