// 方嶼 — GLSL 著色器原始碼
#pragma once

namespace fy::shader {

struct Source {
  const char* vertex;
  const char* fragment;
};

// 編譯時可加上的定義：
//   chunk  CUT 鏤空、A2C 覆蓋率抗鋸齒、ITEM 單一方塊、CRACK 挖掘裂痕、LDR 直接輸出到螢幕
//   shadow CUT
//   box    SHADOW、LDR
extern const Source chunk;     // 地形與單一方塊
extern const Source shadow;    // 陰影貼圖
extern const Source water;
extern const Source sky;
extern const Source box;       // 生物與道具
extern const Source particle;
extern const Source line;      // 選取框
extern const Source beam;      // 燈塔光束
extern const Source bloomDown, bloomUp, compose;  // 後製

}  // namespace fy::shader
