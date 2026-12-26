// 方嶼 — 角色、生物與載具的造型（單位 1/16 格，面朝 -Z）
#pragma once

#include "model/Model.h"

namespace fy::models {

const Model& deer();
const Model& boar();
const Model& bear();
const Model& magpie();
const Model& turtle();
const Model& fish(int variant);  // 0–2
const Model& wraith();
const Model& crab();
const Model& wisp();
const Model& traveler();         // 主角
const std::vector<ModelBox>& arm();  // 第一人稱看得到的手臂
const std::vector<ModelBox>& raft();
const std::vector<ModelBox>& basket();
const std::vector<ModelBox>& arrow();
const std::vector<ModelBox>& fireball();
const std::vector<ModelBox>& rocket();
const std::vector<ModelBox>& bobber();

}  // namespace fy::models
