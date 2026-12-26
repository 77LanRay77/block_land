// 方嶼 — 存檔管理：每個世界一個資料夾
#pragma once

#include <filesystem>
#include <functional>
#include <vector>

#include "game/Level.h"

namespace fy {

struct WorldInfo {
  std::string id;       // 資料夾名稱
  LevelConfig config;
  int day = 1;
  double seconds = 0;   // 總遊玩時間
  i64 lastPlayed = 0;   // Unix 時間
  u32 version = 0;      // 存檔格式的版本
};

class SaveManager {
 public:
  explicit SaveManager(std::filesystem::path root) : root_(std::move(root)) {}

  const std::vector<WorldInfo>& list();  // 最近玩的排在前面
  std::string newId() const;

  void save(const std::string& id, const Level& level);
  WorldInfo info(const std::string& id) const;
  // 主檔損毀時改用上一次的備份；每次都從全新的關卡開始，不會留下讀到一半的內容。
  // 兩份都讀不到才丟出例外
  using MakeLevel = std::function<std::unique_ptr<Level>(const LevelConfig&)>;
  std::unique_ptr<Level> open(const std::string& id, const MakeLevel& make) const;
  bool remove(const std::string& id);  // 移到系統垃圾桶

  std::filesystem::path previewPath(const std::string& id) const { return folder(id) / "preview.png"; }

 private:
  std::filesystem::path folder(const std::string& id) const { return root_ / id; }
  static WorldInfo readHeader(ByteReader& in);
  template <class F> auto withData(const std::string& id, std::size_t limit, F&& f) const;

  std::filesystem::path root_;
  std::optional<std::vector<WorldInfo>> list_;  // 讀過就記住，存檔或刪除後才重讀
};

}  // namespace fy
