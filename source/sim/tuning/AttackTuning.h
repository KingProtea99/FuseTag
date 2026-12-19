#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 술래 공격
MEALKIT_STRUCT(AttackTuning) {
    // Tagger basic attack
    MEALKIT_FIELD(mealkit::f32, attackRange, 2.5f, "공격 사거리 (m, 캐릭터 중심 사이)");
    MEALKIT_FIELD(mealkit::f32, attackHeight, 1.5f, "공격 높이 차 (m)");
    MEALKIT_FIELD(mealkit::f32, attackArc, 0.5f, "공격 범위 (바라보는 방향과의 cos, 0.5 = 좌우 60도)");
    MEALKIT_FIELD(mealkit::Ticks, lungeTime, mealkit::Ticks::seconds(0.6f), "누르고 있으면 돌진하는 최대 시간 (초)");
    MEALKIT_FIELD(mealkit::f32, lungeSpeed, 1.5f, "돌진 속도 배율 (술래 속도에)");
    MEALKIT_FIELD(mealkit::Ticks, hitCooldown, mealkit::Ticks::seconds(2.5f), "적중 후딜 (초)");
    MEALKIT_FIELD(mealkit::Ticks, missCooldown, mealkit::Ticks::seconds(1.5f), "빗나감 후딜 (초)");
    MEALKIT_FIELD(mealkit::f32, cooldownSpeed, 0.4f, "후딜 중 속도 배율");
    MEALKIT_FIELD(mealkit::f32, hitBoostMul, 1.5f, "맞은 생존자 속도 배율");
    MEALKIT_FIELD(mealkit::Ticks, hitBoostTime, mealkit::Ticks::seconds(2.0f), "맞은 생존자가 빨라지는 시간 (초)");
};

template <>
const AttackTuning& tuningOf<AttackTuning>(const World& world);

} // namespace fusetag
