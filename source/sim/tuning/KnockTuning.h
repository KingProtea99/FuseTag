#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 넘어짐
MEALKIT_STRUCT(KnockTuning) {
    // Knockdowns (sim/Players.cpp knock): a pushed or hit survivor flies off as a limp active ragdoll, then stands up
    MEALKIT_FIELD(mealkit::Ticks, knockPushTime, mealkit::Ticks::seconds(1.0f), "밀려 넘어진 생존자가 못 움직이는 시간 (초, 래그돌)");
    MEALKIT_FIELD(mealkit::f32, knockPushUp, 2.5f, "밀 때 위로 띄우는 속도 (m/s, 옆으로는 pushSpeed)");
    MEALKIT_FIELD(mealkit::Ticks, knockHitTime, mealkit::Ticks::seconds(0.8f), "맞아서 넘어진 생존자가 못 움직이는 시간 (초, 그 뒤 hitBoost)");
    MEALKIT_FIELD(mealkit::f32, knockHitSpeed, 7.0f, "맞을 때 날아가는 속도 (m/s, 술래에게서 멀어지는 쪽)");
    MEALKIT_FIELD(mealkit::f32, knockHitUp, 3.0f, "맞을 때 위로 띄우는 속도 (m/s)");
    MEALKIT_FIELD(mealkit::f32, ragdollHeight, 1.6f, "래그돌 키 (m, 캡슐 캐릭터 몸·머리·손발 비율에 맞춤)");
};

template <>
const KnockTuning& tuningOf<KnockTuning>(const World& world);

} // namespace fusetag
