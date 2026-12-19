#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 정보 (발자국·공포·소리)
MEALKIT_STRUCT(InfoTuning) {
    // Loud noise notifications (DbD): where a noise was, shown to taggers through walls
    MEALKIT_FIELD(mealkit::Ticks, noiseLife, mealkit::Ticks::seconds(2.0f), "큰 소리 알림이 술래에게 보이는 시간 (초)");
    // Information and perks (sim/Info.cpp, sim/Perks.cpp)
    MEALKIT_FIELD(mealkit::f32, terrorRadius, 24.0f, "공포 반경 (m, 생존자에게 심장 박동)");
    MEALKIT_FIELD(mealkit::Ticks, footprintLife, mealkit::Ticks::seconds(7.0f), "발자국이 보이는 시간 (초, 술래만)");
    MEALKIT_FIELD(mealkit::Ticks, footprintEvery, mealkit::Ticks::seconds(0.3f), "달리는 생존자가 발자국을 남기는 간격 (초)");
    MEALKIT_FIELD(mealkit::Ticks, exhaustTime, mealkit::Ticks::seconds(40.0f), "탈진 (초, 달리는 동안은 줄지 않음)");
};

template <>
const InfoTuning& tuningOf<InfoTuning>(const World& world);

} // namespace fusetag
