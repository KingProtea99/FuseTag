#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 탈출·조형물
MEALKIT_STRUCT(EscapeTuning) {
    // Crows: settings of the game.crows system in assets/game.compose (sim/Crows.cpp)
    // Escape and statues
    MEALKIT_FIELD(mealkit::Ticks, statueChoiceTime, mealkit::Ticks::seconds(5.0f), "조형물 고르는 시간 (초, 지나면 첫 번째)");
    MEALKIT_FIELD(mealkit::f32, statueMass, 30.0f, "조형물 질량 (kg, 가벼워서 밀린다)");
};

template <>
const EscapeTuning& tuningOf<EscapeTuning>(const World& world);

} // namespace fusetag
