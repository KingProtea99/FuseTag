#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 생존자 상태
MEALKIT_STRUCT(HealthTuning) {
    // Survivor states
    MEALKIT_FIELD(mealkit::Ticks, vulnerableToHealthy, mealkit::Ticks::seconds(40.0f), "취약 → 건강 (초)");
    MEALKIT_FIELD(mealkit::Ticks, downedToVulnerable, mealkit::Ticks::seconds(20.0f), "기절 → 취약 (초)");
};

template <>
const HealthTuning& tuningOf<HealthTuning>(const World& world);

} // namespace fusetag
