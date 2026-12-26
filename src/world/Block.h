// 方嶼 — 方塊基底類別與登錄表
//
// 每一種方塊（含方向、開關等變體）都是一個 Block 物件，世界裡只存它的編號。
// 外觀與硬度等資料放在 BlockProps；「會做什麼」則由子類別覆寫虛擬函式。
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "core/Math.h"
#include "core/Random.h"

namespace fy {

class World;
struct BlockUse;

using BlockId = u16;

enum class RenderType : u8 { None, Cube, Leaves, Cross, Liquid, Model, Glass, Fence, Wire };
enum class ToolType : u8 { None, Pick, Axe, Shovel, Blade, Hoe };
enum class SoundType : u8 { Stone, Grass, Soil, Wood, Sand, Gravel, Leaf, Glass, Snow, Cloth, Metal, Water };
enum class BlockCategory : u8 { Nature, Build, Utility, Signal };
enum class Tint : u8 { None, Grass, Foliage };
enum class Fluid : u8 { None, Water, Lava, Spring };
enum class Push : u8 { Move, Break, Never };  // 被活塞推到時：跟著移動、碎掉、推不動
enum class Direction : u8 { East, West, South, North };

inline constexpr std::array<Direction, 4> kDirections = {Direction::East, Direction::West, Direction::South, Direction::North};
inline constexpr int kDirX[4] = {1, -1, 0, 0};
inline constexpr int kDirZ[4] = {0, 0, 1, -1};
inline constexpr const char* kDirSuffix[4] = {"e", "w", "s", "n"};

inline Direction opposite(Direction d) { return static_cast<Direction>(static_cast<int>(d) ^ 1); }
inline BlockPos neighbor(BlockPos p, Direction d) { return p.offset(kDirX[static_cast<int>(d)], 0, kDirZ[static_cast<int>(d)]); }

// 六個面：0 東 1 西 2 上 3 下 4 南 5 北
inline constexpr int kFaceNormal[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
inline constexpr const char* kFaceSuffix[6] = {"e", "w", "u", "d", "s", "n"};

constexpr int oppositeFace(int face) { return face ^ 1; }
constexpr int faceOf(Direction d) { return static_cast<int>(d) < 2 ? static_cast<int>(d) : static_cast<int>(d) + 2; }
inline std::optional<Direction> horizontal(int face) { return face == 2 || face == 3 ? std::nullopt : std::optional(static_cast<Direction>(face < 2 ? face : face - 2)); }
inline Vec3 normalOf(int face) { return {double(kFaceNormal[face][0]), double(kFaceNormal[face][1]), double(kFaceNormal[face][2])}; }
inline BlockPos step(BlockPos p, int face) { return p.offset(kFaceNormal[face][0], kFaceNormal[face][1], kFaceNormal[face][2]); }

// 模型用的小方塊，單位 1/16 格
struct BlockBox {
  float x0, y0, z0, x1, y1, z1;
  std::string texture = {};  // 空字串代表沿用方塊本身的貼圖
  int glow = 0;
};
inline AABB boxAt(BlockPos p, const BlockBox& b) { return {p.x + b.x0 / 16., p.y + b.y0 / 16., p.z + b.z0 / 16., p.x + b.x1 / 16., p.y + b.y1 / 16., p.z + b.z1 / 16.}; }

// 六面貼圖的描述
class FaceTextures {
 public:
  FaceTextures(const char* all) : side_(all) {}         // NOLINT：允許直接寫字串
  FaceTextures(const std::string& all) : side_(all) {}  // NOLINT
  static FaceTextures column(std::string top, std::string bottom, std::string side, std::string front = {}, Direction facing = Direction::South);
  static FaceTextures each(std::array<std::string, 6> faces);

  template <class Intern> std::array<u16, 6> resolve(Intern&& intern) const {
    std::array<u16, 6> r{};
    if (kind_ == Kind::Each) {
      for (int i = 0; i < 6; i++) r[i] = intern(each_[i]);
      return r;
    }
    r.fill(intern(side_));
    if (kind_ == Kind::Column) {
      r[2] = intern(top_);
      r[3] = intern(bottom_);
      if (!front_.empty()) r[frontFace_] = intern(front_);
    }
    return r;
  }

 private:
  enum class Kind { All, Column, Each };
  Kind kind_ = Kind::All;
  std::string side_, top_, bottom_, front_;
  int frontFace_ = 4;
  std::array<std::string, 6> each_;
};

struct DropRule {
  std::string item;
  int min = 1, max = 1;
  double chance = 1;
};

struct ItemDrop {
  std::string item;
  int count;
};

struct ToolInfo {
  ToolType type = ToolType::None;
  int tier = 0;
  double speed = 1;
};

struct BlockProps {
  FaceTextures textures = "stone";
  RenderType render = RenderType::Cube;
  bool opaque = true;           // 完全不透光、遮住鄰面
  bool solid = true;            // 有碰撞
  int opacity = 15;             // 光線通過時損失的亮度
  int emission = 0;             // 發光 0–15
  int glow = 0;                 // 材質自發光強度
  double hardness = 1;          // 空手挖掘秒數，負值代表挖不動
  ToolType tool = ToolType::None;
  int tier = 0;                 // 需要的工具等級
  SoundType sound = SoundType::Stone;
  Tint tint = Tint::None;       // 隨環境變色
  int sway = 0;                 // 隨風擺動
  std::vector<BlockBox> boxes = {};
  std::string cross = {};       // 附加的交叉面片貼圖
  double crossScale = 1;
  bool cutout = false;          // 鏤空貼圖
  bool replaceable = false;     // 放置方塊時可直接蓋掉
  bool hasItem = true;
  double tall = 1;
  bool jitter = true;           // 位置略微隨機偏移
  bool topOnly = false;
  std::string fluff = {};       // 蓬鬆樹葉貼圖
  std::string base = {};        // 變體所屬的主方塊
  std::string item = {};        // 對應的物品；空字串代表和（主）方塊同名
  BlockCategory category = BlockCategory::Nature;
  std::optional<std::vector<DropRule>> drops = std::nullopt;  // 未指定時掉落自己
};

// 放置方塊時的情境
struct PlacementContext {
  const World& world;
  BlockPos pos;
  Direction look;   // 玩家水平面向
  int face;         // 點擊到的面
  Vec3 hit;         // 命中點（世界座標）
  Vec3 gaze;        // 玩家的視線

  int gazeFace() const;  // 視線最接近六個面的哪一個方向
};

class Block {
 public:
  explicit Block(BlockProps props) : props_(std::move(props)) {}
  virtual ~Block() = default;
  Block(const Block&) = delete;
  Block& operator=(const Block&) = delete;

  BlockId id() const { return id_; }
  const std::string& key() const { return key_; }
  const std::string& name() const { return name_; }
  const std::string& base() const { return props_.base; }
  const std::string& itemKey() const { return itemKey_; }
  const BlockProps& props() const { return props_; }
  bool opaque() const { return props_.opaque; }
  bool solid() const { return props_.solid; }
  bool replaceable() const { return props_.replaceable; }

  // ── 行為：由子類別覆寫 ──
  virtual bool canSurvive(const World&, BlockPos) const { return true; }
  virtual void onNeighborChanged(World&, BlockPos) const {}
  virtual void onRandomTick(World&, BlockPos) const {}
  virtual void onScheduledTick(World&, BlockPos) const {}
  virtual BlockId stateForPlacement(const PlacementContext&) const { return id_; }  // 0 代表這裡放不下
  virtual void afterPlaced(World&, BlockPos) const {}
  virtual bool usable() const { return false; }
  virtual bool onUse(const BlockUse&) const { return false; }
  // 拿著同一種方塊點它時，能不能合成一格（半磚）
  virtual BlockId mergedWith(const std::string& /*heldItem*/, int /*face*/) const { return 0; }
  virtual void collisionBoxes(const World&, BlockPos, std::vector<BlockBox>& out) const;
  virtual std::vector<ItemDrop> drops(const ToolInfo* tool, Random& random) const;
  virtual Fluid fluid() const { return Fluid::None; }
  virtual int fluidLevel() const { return 0; }
  virtual BlockId afterBroken() const { return 0; }        // 被挖掉後留下什麼
  virtual std::optional<Vec3> flamePosition() const { return std::nullopt; }
  virtual bool climbable() const { return false; }
  virtual bool isLog() const { return false; }
  virtual Push push() const;                               // 被活塞推到時
  virtual bool sturdyTop() const { return props_.opaque || props_.render == RenderType::Glass || props_.render == RenderType::Fence; }  // 頂面撐得住火把

  // ── 訊號：規則見 Signal.h ──
  virtual int signal(const World&, BlockPos, int /*face*/) const { return 0; }        // 往 face 那一側送出多強的訊號
  virtual int strongSignal(const World&, BlockPos, int /*face*/) const { return 0; }  // 其中能讓那一側的實心方塊帶電的部分
  virtual bool conducts() const { return props_.opaque; }  // 帶電之後，會再轉給四周的機關
  virtual bool sendsSignal() const { return false; }
  virtual bool readsSignal() const { return false; }
  virtual int wireSides() const { return readsSignal() ? 0xF : 0; }  // 哪幾側接得上硃砂線（第 n 位元代表第 n 個 Direction）
  virtual int watchedFace() const { return -1; }           // 盯著哪一側的變化（偵測器）

  bool canHarvest(const ToolInfo* tool) const { return props_.tier == 0 || (tool && tool->type == props_.tool && tool->tier >= props_.tier); }
  double digSeconds(const ToolInfo* tool) const;

 protected:
  std::vector<ItemDrop> rollDrops(Random& random) const;

  BlockProps props_;

 private:
  friend class BlockRegistry;
  BlockId id_ = 0;
  std::string key_, name_, itemKey_;
};

struct MeshBox {
  float x0, y0, z0, x1, y1, z1;
  std::array<u16, 6> textures;
  u8 glow;
};

// 編譯成平坦陣列，讓網格、光照、碰撞等熱迴圈不必呼叫虛擬函式
struct BlockTables {
  static constexpr int kMax = 1024;
  std::array<RenderType, kMax> render{};
  std::array<u8, kMax> opaque{}, occluder{}, solid{}, opacity{}, emission{}, glow{}, sway{}, fluid{}, level{}, leaf{}, log{}, cutout{}, jitter{}, replaceable{}, topOnly{}, connects{};
  std::array<u8, kMax> sends{}, reads{}, conducts{}, wireSides{};
  std::array<u8, kMax> wire{};     // 硃砂線的強度加一；0 代表不是硃砂線
  std::array<u8, kMax> watches{};  // 偵測器盯著的面加一
  std::array<BlockId, kMax> group{};  // 主方塊的編號：同一種東西的各種狀態相同
  std::array<Tint, kMax> tint{};
  std::array<std::array<u16, 6>, kMax> textures{};
  std::array<int, kMax> fluff{}, cross{};
  std::array<double, kMax> tall{}, crossScale{};
  std::array<std::vector<MeshBox>, kMax> boxes{};
};

class BlockRegistry {
 public:
  static const BlockRegistry& get();

  const Block& operator[](BlockId id) const { return *blocks_[id]; }
  int count() const { return static_cast<int>(blocks_.size()); }
  BlockId find(std::string_view key) const;                // 找不到時回傳 0（空氣）
  BlockId variant(const std::string& prefix, Direction d, const std::string& suffix = {}) const;
  const BlockTables& tables() const { return tables_; }
  const std::vector<std::string>& textureNames() const { return textureNames_; }
  int texture(const std::string& name) const;

 private:
  BlockRegistry();
  template <class T, class... Args> BlockId add(const std::string& key, const std::string& name, BlockProps props, Args&&... args);
  void registerTerrain();
  void registerTrees();
  void registerPlants();
  void registerFluids();
  void registerBuilding();
  void registerUtilities();
  void registerSignals();
  void compile();
  u16 intern(const std::string& texture);

  std::vector<std::unique_ptr<Block>> blocks_;
  std::unordered_map<std::string, BlockId> byKey_;
  std::vector<std::string> textureNames_;
  std::unordered_map<std::string, u16> textureIndex_;
  BlockTables tables_;
};

inline const Block& blockOf(BlockId id) { return BlockRegistry::get()[id]; }

// 程式裡常用的方塊編號，由登錄表填入
namespace block {
inline constexpr BlockId air = 0;
inline BlockId grass, soil, farmland, farmlandWet, stone, slate, marble, basalt, coralstone, mossrock, sand, blacksand, gravel, clay, snow, snowgrass, ice, core;
inline BlockId dawnOre, cinnabarOre, cypressLeaves, camphorLeaves, cherryLeaves, bamboo, bambooTop;
inline BlockId tallgrass, fern, silvergrass, lily, azalea, hydrangea, daylily, mushroom, glowcap, crystal, wildYam, petals, teabush, teabushCut;
inline BlockId seagrass, coralRed, coralGold, coralBlue, water, lava, spring;
inline BlockId dawnLamp, beacon, beaconLit, cracker;
inline BlockId wire;    // 強度 0 的硃砂線；其餘 15 種依強度接在後面
inline BlockId moving;  // 活塞推動中的方塊
}  // namespace block

// 需要模型的方塊以「朝南」為準設計，再旋轉到其他方向
std::vector<BlockBox> rotated(const std::vector<BlockBox>& boxes, Direction d);
// 以「放在地上」為準設計的零件，改成貼著 support 那一面；貼在牆上時，原本的 +z 轉為朝上
std::vector<BlockBox> attached(const std::vector<BlockBox>& boxes, int support, bool alongX = false);

}  // namespace fy
