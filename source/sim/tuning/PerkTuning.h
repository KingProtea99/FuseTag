#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 퍽·낙하
MEALKIT_STRUCT(PerkTuning) {
    // Perk geometry (docs/IMPROVEMENTS_2026-12-09b.md 5.2)
    MEALKIT_FIELD(mealkit::f32, darkBelow, -1.0f, "어둠 친화: 이 높이보다 아래면 지하 (m)");
    MEALKIT_FIELD(mealkit::f32, darkRoof, 8.0f, "어둠 친화: 머리 위 이 거리 안에 막힌 곳이 있으면 실내 (m)");
    MEALKIT_FIELD(mealkit::f32, chaseRange, 18.0f, "추격자: 이 거리 안에서 보이는 생존자가 있으면 추격 중 (m)");
    // Falls (sim/Perks.cpp landed): landing from a height stiffens for a moment, growing with the height
    // (docs/IMPROVEMENTS_2026-12-09c/03_CHARACTER.md 8): none below fallStunHeight, then a straight line up to fallStunHeightLong, capped there
    MEALKIT_FIELD(mealkit::f32, fallStunHeight, 0.8f, "착지 경직이 생기기 시작하는 낙하 높이 (m)");
    MEALKIT_FIELD(mealkit::Ticks, fallStunTime, mealkit::Ticks::seconds(0.15f), "가장 짧은 낙하 경직 (초, 위 높이일 때)");
    MEALKIT_FIELD(mealkit::f32, fallStunHeightLong, 4.0f, "낙하 경직이 가장 길어지는 높이 (m)");
    MEALKIT_FIELD(mealkit::Ticks, fallStunTimeLong, mealkit::Ticks::seconds(0.9f), "가장 긴 낙하 경직 (초, 상한)");
    MEALKIT_FIELD(mealkit::f32, fallStunTaggerMul, 1.2f, "술래의 낙하 경직 배율 (생존자 대비)");
    MEALKIT_FIELD(mealkit::f32, breakfallStunCut, 0.75f, "Breakfall: 낙하 경직이 줄어드는 비율 (0.75 = 75% 감소)");
};

template <>
const PerkTuning& tuningOf<PerkTuning>(const World& world);

} // namespace fusetag
