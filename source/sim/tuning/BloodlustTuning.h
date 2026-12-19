#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 피의 갈망
MEALKIT_STRUCT(BloodlustTuning) {
    // Bloodlust (sim/Perks.cpp updateChase, DbD): a long chase without a hit makes the tagger faster, tier by tier
    MEALKIT_FIELD(mealkit::Ticks, bloodlustDelay, mealkit::Ticks::seconds(15.0f), "피의 갈망: 적중 없이 쫓은 시간이 이만큼이면 1단계 (초)");
    MEALKIT_FIELD(mealkit::Ticks, bloodlustInterval, mealkit::Ticks::seconds(10.0f), "피의 갈망: 다음 단계까지 (초)");
    MEALKIT_FIELD(mealkit::u32, bloodlustTiers, 3, "피의 갈망: 최대 단계 (0이면 끔)");
    MEALKIT_FIELD(mealkit::f32, bloodlustStep, 0.05f, "피의 갈망: 단계마다 빨라지는 비율 (0.05 = 5%)");
};

template <>
const BloodlustTuning& tuningOf<BloodlustTuning>(const World& world);

} // namespace fusetag
