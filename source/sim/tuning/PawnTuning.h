#pragma once

#include "mealkit/core/Math.h"
#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 캐릭터 몸
MEALKIT_STRUCT(PawnTuning) {
    // Characters (engine movement modes, mealkit/sim/Movement.h)
    MEALKIT_FIELD(mealkit::Vec3, gravity, (mealkit::Vec3{0.0f, -20.0f, 0.0f}), "중력 (m/s²)");
    MEALKIT_FIELD(mealkit::f32, pawnHalfHeight, 0.9f, "캐릭터 반 높이 (m)");
    MEALKIT_FIELD(mealkit::f32, pawnRadius, 0.45f, "캐릭터 반지름 (m)");
    MEALKIT_FIELD(mealkit::f32, pawnMass, 80.0f, "캐릭터 질량 (kg)");
    MEALKIT_FIELD(mealkit::f32, spawnSpacing, 1.2f, "스폰 지점보다 많을 때 옆으로 비켜 서는 거리 (m)");
    MEALKIT_FIELD(mealkit::u32, spawnRoundStep, 3, "라운드마다 시작 지점을 몇 칸씩 옮기는지 (지점 수와 서로소면 모두 돌아감)");
    MEALKIT_FIELD(mealkit::f32, waterSpeed, 0.72f, "물속(Water 영역)에서 걷는 속도 배율");
    MEALKIT_FIELD(mealkit::f32, waterDepth, 0.3f, "발이 수면 아래 이만큼 잠기면 물속 (m)");
    MEALKIT_FIELD(mealkit::f32, fallHeight, -20.0f, "이 높이 아래로 떨어지면 리스폰 (m)");
    MEALKIT_FIELD(mealkit::Ticks, respawn, mealkit::Ticks::seconds(1.5f), "리스폰 대기 (초)");
    MEALKIT_FIELD(mealkit::f32, landSpeed, 6.0f, "착지 이벤트를 내는 최소 낙하 속도 (m/s)");
    MEALKIT_FIELD(mealkit::f32, impactSpeed, 3.0f, "부딪힘 이벤트를 내는 최소 속도 (m/s)");
    MEALKIT_FIELD(mealkit::u32, impactsPerTick, 4, "틱당 부딪힘 이벤트 수 (센 것부터)");
};

template <>
const PawnTuning& tuningOf<PawnTuning>(const World& world);

} // namespace fusetag
