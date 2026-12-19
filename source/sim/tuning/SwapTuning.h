#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 역할 교체
MEALKIT_STRUCT(SwapTuning) {
    // Role swap (grabbing a downed survivor)
    MEALKIT_FIELD(mealkit::Ticks, swapHoldTime, mealkit::Ticks::seconds(1.0f), "교체: 기절자 옆에서 누르고 있는 시간 (초)");
    MEALKIT_FIELD(mealkit::f32, swapRange, 1.5f, "교체 거리 (m)");
    MEALKIT_FIELD(mealkit::Ticks, tagHold, mealkit::Ticks::seconds(3.0f), "새 술래가 묶여 있는 시간 (초)");
    MEALKIT_FIELD(mealkit::f32, escapeBoost, 1.5f, "교체 직후 새 생존자 속도 배율");
    MEALKIT_FIELD(mealkit::Ticks, escapeBoostTime, mealkit::Ticks::seconds(3.0f), "교체 직후 빨라지는 시간 (초)");
    MEALKIT_FIELD(mealkit::Ticks, tagBackImmunity, mealkit::Ticks::seconds(10.0f), "새 술래에게 공격받지 않는 시간 (초)");
};

template <>
const SwapTuning& tuningOf<SwapTuning>(const World& world);

} // namespace fusetag
