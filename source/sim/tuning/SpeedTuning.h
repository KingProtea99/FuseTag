#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 이동 속도
MEALKIT_STRUCT(SpeedTuning) {
    // Speeds (m/s; move.speed is only the engine's reference, these are what characters run at)
    MEALKIT_FIELD(mealkit::f32, speedScale, 1.011f, "모든 캐릭터 이동 속도 배율 (아래 속도 전부에 곱함)");
    MEALKIT_FIELD(mealkit::f32, survivorRun, 4.0f, "생존자 달리기 (m/s, 기본 이동)");
    MEALKIT_FIELD(mealkit::f32, walk, 2.26f, "걷기 (m/s)");
    MEALKIT_FIELD(mealkit::f32, crouch, 1.13f, "앉기 (m/s)");
    MEALKIT_FIELD(mealkit::f32, crawl, 0.7f, "기절해서 기어가기 (m/s)");
    MEALKIT_FIELD(mealkit::f32, taggerSpeed, 4.6f, "술래 (m/s)");
    MEALKIT_FIELD(mealkit::f32, statueSpeed, 3.0f, "조형물 (m/s)");
};

template <>
const SpeedTuning& tuningOf<SpeedTuning>(const World& world);

} // namespace fusetag
