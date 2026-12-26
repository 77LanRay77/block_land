// 方嶼 — 檔案位置與作業系統的檔案操作
#pragma once

#include <filesystem>
#include <optional>
#include <vector>

#include "core/Math.h"

namespace fy {

std::filesystem::path supportDirectory();                 // ~/Library/Application Support/Fangyu
bool moveToTrash(const std::filesystem::path& path);      // 移到系統垃圾桶，反悔時還救得回來
void revealInFinder(const std::filesystem::path& path);

std::optional<std::vector<u8>> readFile(const std::filesystem::path& path, std::size_t limit = SIZE_MAX);  // 最多讀取 limit 位元組
// 先寫到暫存檔再改名，寫到一半當機也不會毀掉原本的檔案；失敗時丟出例外
void writeFile(const std::filesystem::path& path, const std::vector<u8>& bytes);

}  // namespace fy
