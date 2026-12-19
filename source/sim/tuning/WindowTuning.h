#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 창틀
MEALKIT_STRUCT(WindowTuning) {
    // Windows (sim/Windows.cpp)
    // Three vault speeds like DbD (docs/IMPROVEMENTS_2026-12-09b.md 4.4): fast = running, lined up and with a run-up (loud noise);
    // medium = running otherwise; slow = walking, crouching or standing
    MEALKIT_FIELD(mealkit::Ticks, vaultFast, mealkit::Ticks::seconds(0.5f), "빠른 넘기 (초, 큰 소리 알림)");
    MEALKIT_FIELD(mealkit::Ticks, vaultRun, mealkit::Ticks::seconds(0.9f), "중간 넘기: 달리지만 빠른 넘기 조건이 아님 (초)");
    MEALKIT_FIELD(mealkit::Ticks, vaultWalk, mealkit::Ticks::seconds(1.5f), "일반 넘기: 걷기·앉기·정지 (초)");
    MEALKIT_FIELD(mealkit::Ticks, vaultTagger, mealkit::Ticks::seconds(1.7f), "술래가 넘기 (초)");
    MEALKIT_FIELD(mealkit::f32, vaultFastAngle, 30.0f, "빠른 넘기: 창틀을 정면으로 보는 각도 한계 (도)");
    MEALKIT_FIELD(mealkit::Ticks, vaultFastRunup, mealkit::Ticks::seconds(0.4f), "빠른 넘기: 직전에 계속 달린 시간 (초)");
    MEALKIT_FIELD(mealkit::f32, vaultReach, 1.2f, "창틀 면에서 넘기 시작할 수 있는 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, vaultHeight, 0.6f, "넘을 때 떠오르는 높이 (m)");
    MEALKIT_FIELD(mealkit::u32, windowBlockCount, 3, "창틀 봉쇄: 한 생존자가 같은 창틀을 연달아 넘는 횟수 (0이면 끔)");
    MEALKIT_FIELD(mealkit::Ticks, windowStreakTime, mealkit::Ticks::seconds(30.0f), "창틀 봉쇄: 이 시간 안에 다시 넘어야 연달아 넘은 것 (초, 한 추격)");
    MEALKIT_FIELD(mealkit::Ticks, windowBlockTime, mealkit::Ticks::seconds(15.0f), "창틀 봉쇄: 생존자가 못 넘는 시간 (초, 술래는 넘음)");
};

template <>
const WindowTuning& tuningOf<WindowTuning>(const World& world);

} // namespace fusetag
