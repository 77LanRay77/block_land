#include "platform/Files.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <stdexcept>

namespace fy {

namespace fs = std::filesystem;

fs::path supportDirectory() {
  const char* home = std::getenv("HOME");
  return fs::path(home ? home : ".") / "Library" / "Application Support" / "Fangyu";
}

std::optional<std::vector<u8>> readFile(const fs::path& path, std::size_t limit) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) return std::nullopt;
  std::vector<u8> bytes(std::min(limit, static_cast<std::size_t>(in.tellg())));
  in.seekg(0);
  in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  if (!in) return std::nullopt;
  return bytes;
}

void writeFile(const fs::path& path, const std::vector<u8>& bytes) {
  fs::create_directories(path.parent_path());
  fs::path temporary = path;
  temporary += ".tmp";
  {
    std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.flush();
    if (!out) throw std::runtime_error("無法寫入檔案：" + path.string());
  }
  fs::rename(temporary, path);
}

}  // namespace fy
