#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 가마솥
MEALKIT_STRUCT(CauldronTuning) {
    // Cauldrons (rules v3: shared progress per cauldron; cauldronsNeeded done power the exit gates)
    // Stirring (docs/IMPROVEMENTS_2026-12-09b.md 4.2): circle the mouse; every tick circling the right way between the two rates counts
    MEALKIT_FIELD(mealkit::Ticks, brewTime, mealkit::Ticks::seconds(70.0f), "가마솥 하나를 혼자 끓이는 시간 (초, 제대로 저은 시간만 셈)");
    MEALKIT_FIELD(mealkit::u32, cauldronsNeeded, 5, "출구에 마력이 들어오는 다 끓은 가마솥 수 (맵에 더 적으면 전부)");
    MEALKIT_FIELD(mealkit::f32, cauldronRange, 1.8f, "가마솥을 젓고 걷어차는 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, stirMinRate, 0.5f, "진행되는 가장 느린 젓기 (초당 바퀴)");
    MEALKIT_FIELD(mealkit::f32, stirMaxRate, 3.0f, "이보다 빠르면 넘쳐서 진행 안 됨 (초당 바퀴)");
    MEALKIT_FIELD(mealkit::f32, stirSmooth, 0.2f, "젓는 빠르기를 부드럽게 하는 정도 (틱마다 새 값의 비율, 0~1)");
    // Reverse checks (replace the timing needle): announced, then the arrow flips and the stirrer has skillZone to circle the other way
    MEALKIT_FIELD(mealkit::Ticks, skillCheckMin, mealkit::Ticks::seconds(5.0f), "반대로 돌리기 체크 간격 최소 (초)");
    MEALKIT_FIELD(mealkit::Ticks, skillCheckMax, mealkit::Ticks::seconds(9.0f), "반대로 돌리기 체크 간격 최대 (초)");
    MEALKIT_FIELD(mealkit::Ticks, skillWarn, mealkit::Ticks::seconds(0.6f), "예고: 물약 색이 바뀌고 방향이 뒤집히기까지 (초)");
    MEALKIT_FIELD(mealkit::Ticks, skillZone, mealkit::Ticks::seconds(0.8f), "방향이 뒤집힌 뒤 반대로 돌릴 시간 (초, 넘기면 실패)");
    MEALKIT_FIELD(mealkit::Ticks, skillGreat, mealkit::Ticks::seconds(0.3f), "이 안에 반대로 돌리면 대성공 (초)");
    MEALKIT_FIELD(mealkit::u32, skillGreatBonus, 2, "대성공 보너스 진행도 (brewTime의 %)");
    MEALKIT_FIELD(mealkit::Ticks, skillFailPause, mealkit::Ticks::seconds(3.0f), "체크 실패: 진행이 멈추는 시간 (초, 거품 폭발 + 큰 소리 알림)");
    MEALKIT_FIELD(mealkit::f32, botStirRate, 1.2f, "봇이 젓는 빠르기 (초당 바퀴)");
    MEALKIT_FIELD(mealkit::Ticks, kickTime, mealkit::Ticks::seconds(1.5f), "술래의 걷어차기: 누르고 있는 시간 (초)");
    MEALKIT_FIELD(mealkit::f32, kickPenalty, 0.15f, "걷어차인 가마솥 진행 감소 (brewTime 비율)");
    MEALKIT_FIELD(mealkit::Ticks, kickLockout, mealkit::Ticks::seconds(5.0f), "걷어찬 가마솥을 못 쓰는 시간 (초)");
};

template <>
const CauldronTuning& tuningOf<CauldronTuning>(const World& world);

} // namespace fusetag
