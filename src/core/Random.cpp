#include "core/Random.h"

#include <cstdlib>
#include <string>

namespace fy {

static u32 finalize(u32 h) {
  h = (h ^ (h >> 13)) * 1274126177u;
  h = (h ^ (h >> 16)) * 2246822519u;
  return h ^ (h >> 13);
}

u32 hash2(i32 x, i32 z, u32 seed) {
  return finalize(static_cast<u32>(x) * 374761393u ^ static_cast<u32>(z) * 668265263u ^ seed * 1442695041u);
}

u32 hash3(i32 x, i32 y, i32 z, u32 seed) {
  return finalize(static_cast<u32>(x) * 374761393u ^ static_cast<u32>(y) * 1103515245u ^ static_cast<u32>(z) * 668265263u ^ seed * 1442695041u);
}

u32 seedFromText(std::string_view s) {
  const std::string text(s);
  const std::size_t start = !text.empty() && text[0] == '-' ? 1 : 0;
  const std::size_t digits = text.size() - start;
  if (digits >= 1 && digits <= 10 && text.find_first_not_of("0123456789", start) == std::string::npos)
    return static_cast<u32>(std::strtoll(text.c_str(), nullptr, 10));
  u32 h = 2166136261u;
  for (const char c : text) h = (h ^ static_cast<u8>(c)) * 16777619u;
  return h;
}

}  // namespace fy
