#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 출구
MEALKIT_STRUCT(ExitTuning) {
    // Exits (sim/Exits.cpp)
    MEALKIT_FIELD(mealkit::Ticks, gateOpenTime, mealkit::Ticks::seconds(15.0f), "출구 열기 (초, 손을 떼도 진행은 남음)");
    MEALKIT_FIELD(mealkit::f32, gateReach, 1.5f, "출구 상자 면에서 열 수 있는 거리 (m)");
    MEALKIT_FIELD(mealkit::Ticks, collapseTime, mealkit::Ticks::seconds(120.0f), "붕괴: 출구가 처음 열리면 남은 시간을 이만큼으로 (초)");
    MEALKIT_FIELD(mealkit::u32, hatchSurvivors, 1, "비상 출구: 남은 생존자가 이 이하면 열림 (0이면 끔)");
    MEALKIT_FIELD(mealkit::f32, hatchRange, 1.5f, "비상 출구로 뛰어드는 거리 (m)");
};

template <>
const ExitTuning& tuningOf<ExitTuning>(const World& world);

} // namespace fusetag
