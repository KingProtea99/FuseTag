#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 밀기
MEALKIT_STRUCT(PushTuning) {
    // Pushing (sim/Push.cpp): a survivor taps the primary button with nothing to interact with
    MEALKIT_FIELD(mealkit::f32, pushRange, 1.2f, "밀기 거리 (m, 캐릭터 중심 사이)");
    MEALKIT_FIELD(mealkit::f32, pushArc, 0.5f, "밀기 범위 (바라보는 방향과의 cos, 0.5 = 좌우 60도)");
    MEALKIT_FIELD(mealkit::f32, pushSpeed, 6.0f, "미는 속도 (m/s, 80kg 캐릭터 기준: 가벼운 것은 √(80/질량)배)");
    MEALKIT_FIELD(mealkit::Ticks, pushCooldown, mealkit::Ticks::seconds(1.5f), "밀기 쿨타임 (초)");
};

template <>
const PushTuning& tuningOf<PushTuning>(const World& world);

} // namespace fusetag
