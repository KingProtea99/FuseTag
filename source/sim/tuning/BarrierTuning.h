#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 마법 장벽
MEALKIT_STRUCT(BarrierTuning) {
    // Magic barriers (sim/Barriers.cpp)
    MEALKIT_FIELD(mealkit::Ticks, barrierRaise, mealkit::Ticks::seconds(0.3f), "장벽 세우기 (초)");
    MEALKIT_FIELD(mealkit::Ticks, barrierStun, mealkit::Ticks::seconds(2.0f), "장벽 자리에 있던 술래 기절 (초)");
    MEALKIT_FIELD(mealkit::Ticks, barrierPass, mealkit::Ticks::seconds(1.2f), "생존자가 장벽 지나가기 (초)");
    MEALKIT_FIELD(mealkit::Ticks, barrierBreak, mealkit::Ticks::seconds(2.34f), "술래가 장벽 부수기 (초)");
    MEALKIT_FIELD(mealkit::f32, barrierReach, 1.4f, "장벽 면에서 쓸 수 있는 거리 (m)");
};

template <>
const BarrierTuning& tuningOf<BarrierTuning>(const World& world);

} // namespace fusetag
