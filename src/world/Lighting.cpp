#include "world/Lighting.h"

namespace fy {

namespace {
constexpr int kQueueMask = (1 << 20) - 1;
constexpr int kStepX[6] = {1, -1, 0, 0, 0, 0};
constexpr int kStepZ[6] = {0, 0, 1, -1, 0, 0};
constexpr int kStepY[6] = {0, 0, 0, 0, -1, 1};
constexpr int kDown = 4;

int packCell(int x, int y, int z) { return x | z << 7 | y << 14; }
}  // namespace

ChunkLighter::ChunkLighter() : sky_(kArea * kLayers), block_(kArea * kLayers), top_(kArea), queue_(kQueueMask + 1) {}

const std::vector<u8>& ChunkLighter::compute(std::vector<BlockId>& bl) {
  const BlockTables& t = BlockRegistry::get().tables();
  constexpr int W = kWidth, A = kArea, N = kArea * kLayers;
  std::fill(sky_.begin(), sky_.end(), u8{0});
  std::fill(block_.begin(), block_.end(), u8{0});
  std::fill(top_.begin(), top_.end(), i16{0});

  // 邊界封死，避免光線繞出範圍
  for (int y = 0; y < kLayers; y++) {
    const int b = y * A;
    for (int i = 0; i < W; i++) bl[b + i] = bl[b + (W - 1) * W + i] = bl[b + i * W] = bl[b + i * W + W - 1] = block::stone;
  }

  // 由天頂直射而下
  for (int z = 1; z < W - 1; z++)
    for (int x = 1; x < W - 1; x++) {
      const int c = z * W + x;
      int y = kLayers - 1, i = c + y * A;
      while (y > 0 && t.opacity[bl[i]] == 0) {
        sky_[i] = 15;
        i -= A;
        y--;
      }
      top_[c] = static_cast<i16>(y);
    }

  head_ = tail_ = 0;
  auto push = [this](int i) {
    queue_[tail_] = i;
    tail_ = (tail_ + 1) & kQueueMask;
  };
  // 只需從比鄰居高的那幾格開始擴散
  for (int z = 1; z < W - 1; z++)
    for (int x = 1; x < W - 1; x++) {
      const int c = z * W + x, h = top_[c];
      const int m = std::max({static_cast<int>(top_[c - 1]), static_cast<int>(top_[c + 1]), static_cast<int>(top_[c - W]), static_cast<int>(top_[c + W]), h + 1});
      for (int y = h + 1; y <= m && y < kLayers; y++) push(c + y * A);
    }
  spread(sky_, bl, true);

  head_ = tail_ = 0;
  for (int i = A; i < N - A; i++)
    if (const u8 e = t.emission[bl[i]]) {
      block_[i] = e;
      push(i);
    }
  spread(block_, bl, false);

  for (int i = 0; i < N; i++) sky_[i] = static_cast<u8>(sky_[i] << 4 | block_[i]);
  return sky_;
}

void ChunkLighter::spread(std::vector<u8>& light, const std::vector<BlockId>& bl, bool sky) {
  const BlockTables& t = BlockRegistry::get().tables();
  constexpr int N = kArea * kLayers;
  constexpr int kOffset[6] = {1, -1, kWidth, -kWidth, -kArea, kArea};
  while (head_ != tail_) {
    const int i = queue_[head_];
    head_ = (head_ + 1) & kQueueMask;
    const int l = light[i];
    if (l < 2) continue;
    for (int d = 0; d < 6; d++) {
      const int n = i + kOffset[d];
      if (n < 0 || n >= N) continue;
      const int o = t.opacity[bl[n]];
      if (o >= 15) continue;
      const int v = sky && d == kDown && l == 15 && o == 0 ? 15 : l - std::max(1, o);
      if (v > light[n]) {
        light[n] = static_cast<u8>(v);
        queue_[tail_] = n;
        tail_ = (tail_ + 1) & kQueueMask;
      }
    }
  }
}

void Relighter::update(int x, int y, int z) {
  const int cx = x >> 4, cz = z >> 4;
  originX_ = (cx - 2) * 16;
  originZ_ = (cz - 2) * 16;
  for (int j = 0; j < 5; j++)
    for (int i = 0; i < 5; i++) {
      Chunk* c = lookup_(cx - 2 + i, cz - 2 + j);
      grid_[j * 5 + i] = c && c->hasLight() ? c : nullptr;
    }
  if (!grid_[12]) return;
  channel(0, x - originX_, y, z - originZ_);
  channel(4, x - originX_, y, z - originZ_);
}

void Relighter::channel(int shift, int sx, int sy, int sz) {
  const BlockTables& t = BlockRegistry::get().tables();
  const int keep = shift ? 15 : 240;
  const bool sky = shift == 4;
  add_.clear();
  remove_.clear();
  removeLevel_.clear();
  auto inside = [](int x, int y, int z) { return y >= 0 && y < kWorldHeight && x >= 0 && z >= 0 && x <= 79 && z <= 79; };
  auto level = [shift](const Chunk* c, int i) { return c->light[i] >> shift & 15; };
  auto store = [&](Chunk* c, int i, int v, int x, int y, int z) {
    c->light[i] = static_cast<u8>((c->light[i] & keep) | v << shift);
    mark_(originX_ + x, y, originZ_ + z);
  };

  Chunk* c0 = chunkAt(sx, sz);
  const int i0 = blockIndex(sx, sy, sz), p0 = packCell(sx, sy, sz);
  if (const int old = level(c0, i0)) {
    store(c0, i0, 0, sx, sy, sz);
    remove_.push_back(p0);
    removeLevel_.push_back(static_cast<u8>(old));
  }

  // 先移除受影響的光
  for (std::size_t h = 0; h < remove_.size(); h++) {
    const int p = remove_[h], l = removeLevel_[h], x = p & 127, z = p >> 7 & 127, y = p >> 14;
    for (int d = 0; d < 6; d++) {
      const int nx = x + kStepX[d], nz = z + kStepZ[d], ny = y + kStepY[d];
      if (!inside(nx, ny, nz)) continue;
      Chunk* c = chunkAt(nx, nz);
      if (!c) continue;
      const int i = blockIndex(nx, ny, nz), L = level(c, i);
      if (!L) continue;
      const int np = packCell(nx, ny, nz);
      if (L < l || (sky && d == kDown && l == 15 && L == 15)) {
        store(c, i, 0, nx, ny, nz);
        remove_.push_back(np);
        removeLevel_.push_back(static_cast<u8>(L));
        if (!sky)
          if (const int e = t.emission[c->block(i)]) {
            c->light[i] = static_cast<u8>(c->light[i] | e);
            add_.push_back(np);
          }
      } else {
        add_.push_back(np);
      }
    }
  }

  // 再從邊界與新光源補回來
  const BlockId id = c0->block(i0);
  if (!sky && t.emission[id]) {
    store(c0, i0, t.emission[id], sx, sy, sz);
    add_.push_back(p0);
  }
  if (sky && sy == kWorldHeight - 1 && t.opacity[id] == 0) {
    store(c0, i0, 15, sx, sy, sz);
    add_.push_back(p0);
  }
  for (int d = 0; d < 6; d++) {
    const int nx = sx + kStepX[d], nz = sz + kStepZ[d], ny = sy + kStepY[d];
    if (ny < 0 || ny >= kWorldHeight) continue;
    const Chunk* c = chunkAt(nx, nz);
    if (c && level(c, blockIndex(nx, ny, nz))) add_.push_back(packCell(nx, ny, nz));
  }
  for (std::size_t h = 0; h < add_.size(); h++) {
    const int p = add_[h], x = p & 127, z = p >> 7 & 127, y = p >> 14;
    const int l = level(chunkAt(x, z), blockIndex(x, y, z));
    if (l < 2) continue;
    for (int d = 0; d < 6; d++) {
      const int nx = x + kStepX[d], nz = z + kStepZ[d], ny = y + kStepY[d];
      if (!inside(nx, ny, nz)) continue;
      Chunk* c = chunkAt(nx, nz);
      if (!c) continue;
      const int i = blockIndex(nx, ny, nz), o = t.opacity[c->block(i)];
      if (o >= 15) continue;
      const int v = sky && d == kDown && l == 15 && o == 0 ? 15 : l - std::max(1, o);
      if (v > level(c, i)) {
        store(c, i, v, nx, ny, nz);
        add_.push_back(packCell(nx, ny, nz));
      }
    }
  }
}

}  // namespace fy
