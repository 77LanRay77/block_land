#include "world/Block.h"

#include <stdexcept>

#include "world/BlockTypes.h"
#include "world/SignalBlocks.h"

namespace fy {

FaceTextures FaceTextures::column(std::string top, std::string bottom, std::string side, std::string front, Direction facing) {
  FaceTextures f(side);
  f.kind_ = Kind::Column;
  f.top_ = std::move(top);
  f.bottom_ = std::move(bottom);
  f.front_ = std::move(front);
  constexpr int kDirFace[4] = {0, 1, 4, 5};
  f.frontFace_ = kDirFace[static_cast<int>(facing)];
  return f;
}

FaceTextures FaceTextures::each(std::array<std::string, 6> faces) {
  FaceTextures f(faces[0]);
  f.kind_ = Kind::Each;
  f.each_ = std::move(faces);
  return f;
}

std::vector<BlockBox> rotated(const std::vector<BlockBox>& boxes, Direction d) {
  std::vector<BlockBox> out = boxes;
  for (BlockBox& b : out) {
    const BlockBox o = b;
    switch (d) {
      case Direction::South: break;
      case Direction::North: b.x0 = 16 - o.x1; b.z0 = 16 - o.z1; b.x1 = 16 - o.x0; b.z1 = 16 - o.z0; break;
      case Direction::East: b.x0 = o.z0; b.z0 = 16 - o.x1; b.x1 = o.z1; b.z1 = 16 - o.x0; break;
      case Direction::West: b.x0 = 16 - o.z1; b.z0 = o.x0; b.x1 = 16 - o.z0; b.z1 = o.x1; break;
    }
  }
  return out;
}

std::vector<BlockBox> attached(const std::vector<BlockBox>& boxes, int support, bool alongX) {
  std::vector<BlockBox> out = boxes;
  for (BlockBox& b : out) {
    // 原本的三個軸：a 是寬、h 是離開支撐面的高度、l 是長
    const std::array<float, 2> a{b.x0, b.x1}, h{b.y0, b.y1}, l{b.z0, b.z1};
    const std::array<float, 2> down{16 - h[1], 16 - h[0]};
    auto put = [&b](const std::array<float, 2>& x, const std::array<float, 2>& y, const std::array<float, 2>& z) {
      b.x0 = x[0]; b.x1 = x[1]; b.y0 = y[0]; b.y1 = y[1]; b.z0 = z[0]; b.z1 = z[1];
    };
    switch (support) {
      case 0: put(down, l, a); break;
      case 1: put(h, l, a); break;
      case 2: alongX ? put(l, down, a) : put(a, down, l); break;
      case 3: alongX ? put(l, h, a) : put(a, h, l); break;
      case 4: put(a, l, down); break;
      default: put(a, l, h); break;
    }
  }
  return out;
}

int PlacementContext::gazeFace() const {
  const double x = std::abs(gaze.x), y = std::abs(gaze.y), z = std::abs(gaze.z);
  if (y >= x && y >= z) return gaze.y > 0 ? 2 : 3;
  if (x >= z) return gaze.x > 0 ? 0 : 1;
  return gaze.z > 0 ? 4 : 5;
}

void Block::collisionBoxes(const World&, BlockPos, std::vector<BlockBox>& out) const {
  if (props_.render == RenderType::Model) out.insert(out.end(), props_.boxes.begin(), props_.boxes.end());
  else if (props_.render == RenderType::Cross) out.push_back({3, 0, 3, 13, 13, 13});
  else out.push_back({0, 0, 0, 16, 16, 16});
}

Push Block::push() const {
  if (props_.replaceable || !props_.solid) return Push::Break;
  return props_.hardness < 0 ? Push::Never : Push::Move;
}

std::vector<ItemDrop> Block::rollDrops(Random& random) const {
  if (!props_.drops) return {{itemKey_, 1}};
  std::vector<ItemDrop> out;
  for (const DropRule& rule : *props_.drops)
    if (rule.chance >= 1 || random.chance(rule.chance)) out.push_back({rule.item, random.between(rule.min, rule.max)});
  return out;
}

std::vector<ItemDrop> Block::drops(const ToolInfo* tool, Random& random) const { return canHarvest(tool) ? rollDrops(random) : std::vector<ItemDrop>{}; }

double Block::digSeconds(const ToolInfo* tool) const {
  if (props_.hardness < 0) return 1e9;
  if (props_.hardness <= .05) return .04;
  const bool right = tool && tool->type == props_.tool;
  return props_.hardness * (canHarvest(tool) ? 1 : 1.7) / (right ? tool->speed : 1);
}

const BlockRegistry& BlockRegistry::get() {
  static const BlockRegistry registry;
  return registry;
}

BlockRegistry::BlockRegistry() {
  registerTerrain();
  registerTrees();
  registerPlants();
  registerFluids();
  registerBuilding();
  registerUtilities();
  registerSignals();
  compile();
}

BlockId BlockRegistry::find(std::string_view key) const {
  const auto it = byKey_.find(std::string(key));
  return it == byKey_.end() ? BlockId{0} : it->second;
}

BlockId BlockRegistry::variant(const std::string& prefix, Direction d, const std::string& suffix) const { return find(prefix + kDirSuffix[static_cast<int>(d)] + suffix); }

int BlockRegistry::texture(const std::string& name) const {
  const auto it = textureIndex_.find(name);
  if (it == textureIndex_.end()) throw std::runtime_error("沒有這張貼圖：" + name);
  return it->second;
}

u16 BlockRegistry::intern(const std::string& name) {
  const auto [it, added] = textureIndex_.try_emplace(name, static_cast<u16>(textureNames_.size()));
  if (added) textureNames_.push_back(name);
  return it->second;
}

// 把物件資料攤平成陣列，並為每張用到的貼圖配置圖層編號
void BlockRegistry::compile() {
  for (const char* extra : {"tuft", "flame", "dawn_glow", "dawn_dim"}) intern(extra);
  for (int i = 0; i < 8; i++) intern("crack_" + std::to_string(i));
  BlockTables& t = tables_;
  t.fluff.fill(-1);
  t.cross.fill(-1);
  auto resolve = [this](const std::string& name) { return intern(name); };
  for (const auto& owned : blocks_) {
    const Block& b = *owned;
    const BlockProps& p = b.props_;
    const BlockId i = b.id_;
    const Fluid fluid = b.fluid();
    t.render[i] = p.render;
    t.opaque[i] = p.opaque;
    t.solid[i] = p.solid;
    t.opacity[i] = static_cast<u8>(p.opacity);
    t.emission[i] = static_cast<u8>(p.emission);
    t.glow[i] = static_cast<u8>(p.glow);
    t.tint[i] = p.tint;
    t.sway[i] = static_cast<u8>(p.sway);
    t.leaf[i] = p.render == RenderType::Leaves;
    t.log[i] = b.isLog();
    t.occluder[i] = p.opaque || p.render == RenderType::Leaves;
    t.fluid[i] = static_cast<u8>(fluid);
    t.level[i] = static_cast<u8>(b.fluidLevel());
    t.cutout[i] = p.cutout;
    t.jitter[i] = p.jitter;
    t.tall[i] = p.tall;
    t.replaceable[i] = p.replaceable;
    t.topOnly[i] = p.topOnly;
    t.sends[i] = b.sendsSignal();
    t.reads[i] = b.readsSignal();
    t.conducts[i] = b.conducts();
    t.wireSides[i] = static_cast<u8>(b.wireSides());
    t.watches[i] = static_cast<u8>(b.watchedFace() + 1);
    t.group[i] = byKey_.at(p.base);
    if (const auto* wire = dynamic_cast<const WireBlock*>(&b)) t.wire[i] = static_cast<u8>(wire->strength() + 1);
    t.connects[i] = p.opaque || p.render == RenderType::Fence || dynamic_cast<const DoorBlock*>(&b) != nullptr;
    t.textures[i] = p.textures.resolve(resolve);
    if (!p.fluff.empty()) t.fluff[i] = intern(p.fluff);
    if (!p.cross.empty()) t.cross[i] = intern(p.cross);
    t.crossScale[i] = p.crossScale;
    for (const BlockBox& box : p.boxes) {
      MeshBox m{box.x0, box.y0, box.z0, box.x1, box.y1, box.z1, t.textures[i], static_cast<u8>(box.glow)};
      if (!box.texture.empty()) m.textures.fill(intern(box.texture));
      t.boxes[i].push_back(m);
    }
  }
}

}  // namespace fy
