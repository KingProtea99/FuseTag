#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 씬
MEALKIT_STRUCT(SceneTuning) {
    // Scene
    MEALKIT_FIELD(mealkit::f32, solidFriction, 0.8f, "씬 충돌 물체 마찰");
};

template <>
const SceneTuning& tuningOf<SceneTuning>(const World& world);

} // namespace fusetag
