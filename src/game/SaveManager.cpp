#include "game/SaveManager.h"

#include <chrono>
#include <ctime>

#include "core/Bytes.h"
#include "platform/Files.h"

namespace fy {

namespace fs = std::filesystem;

namespace {
constexpr u32 kMagic = 0x56535946;  // "FYSV"
constexpr std::size_t kHeaderBytes = 4096;  // 列出世界時只讀檔案開頭

i64 now() { return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }
}  // namespace

std::string SaveManager::newId() const {
  const std::time_t t = std::time(nullptr);
  char stamp[32];
  std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", std::localtime(&t));
  std::string id = stamp;
  for (int i = 2; fs::exists(folder(id)); i++) id = std::string(stamp) + "-" + std::to_string(i);
  return id;
}

WorldInfo SaveManager::readHeader(ByteReader& in) {
  if (in.get<u32>() != kMagic) throw std::runtime_error("這不是方嶼的存檔");
  WorldInfo w;
  w.version = in.get<u32>();
  if (w.version > Level::kSaveVersion) throw std::runtime_error("這個存檔來自較新的版本");
  w.config.name = in.text();
  w.config.seed = in.get<u32>();
  w.config.building = in.get<u8>() != 0;
  w.config.monsters = in.get<u8>() != 0;
  w.day = in.get<i32>();
  w.seconds = in.get<double>();
  w.lastPlayed = in.get<i64>();
  return w;
}

void SaveManager::save(const std::string& id, const Level& level) {
  ByteWriter out;
  out.put(kMagic);
  out.put(Level::kSaveVersion);
  const LevelConfig& c = level.config();
  out.put(c.name);
  out.put(c.seed);
  out.put(static_cast<u8>(c.building));
  out.put(static_cast<u8>(c.monsters));
  out.put(static_cast<i32>(level.clock().day()));
  out.put(level.seconds());
  out.put(now());
  level.save(out);

  const fs::path file = folder(id) / "level.dat", backup = folder(id) / "level.bak";
  std::error_code ignored;
  fs::rename(file, backup, ignored);  // 第一次存檔時還沒有舊檔
  writeFile(file, out.bytes());
  list_.reset();
}

template <class F> auto SaveManager::withData(const std::string& id, std::size_t limit, F&& f) const {
  std::string reason = "找不到存檔";
  for (const char* name : {"level.dat", "level.bak"}) {
    auto bytes = readFile(folder(id) / name, limit);
    if (!bytes) continue;
    try {
      ByteReader in(std::move(*bytes));
      return f(in);
    } catch (const std::exception& e) {
      reason = e.what();
    }
  }
  throw std::runtime_error(reason);
}

WorldInfo SaveManager::info(const std::string& id) const {
  WorldInfo w = withData(id, kHeaderBytes, [](ByteReader& in) { return readHeader(in); });
  w.id = id;
  return w;
}

std::unique_ptr<Level> SaveManager::open(const std::string& id, const MakeLevel& make) const {
  return withData(id, SIZE_MAX, [&](ByteReader& in) {
    const WorldInfo world = readHeader(in);
    auto level = make(world.config);
    level->load(in, world.version);
    return level;
  });
}

bool SaveManager::remove(const std::string& id) {
  list_.reset();
  return moveToTrash(folder(id));
}

const std::vector<WorldInfo>& SaveManager::list() {
  if (list_) return *list_;
  list_.emplace();
  std::error_code ignored;
  for (const auto& entry : fs::directory_iterator(root_, ignored)) {
    if (!entry.is_directory()) continue;
    try {
      list_->push_back(info(entry.path().filename().string()));
    } catch (const std::exception&) {  // 不是世界資料夾，或已經損毀
    }
  }
  std::sort(list_->begin(), list_->end(), [](const WorldInfo& a, const WorldInfo& b) { return a.lastPlayed > b.lastPlayed; });
  return *list_;
}

}  // namespace fy
