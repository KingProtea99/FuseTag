#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 봇·길찾기
MEALKIT_STRUCT(BotTuning) {
    // Bots (nav grid paths)
    MEALKIT_FIELD(mealkit::Ticks, botThink, mealkit::Ticks::seconds(0.4f), "봇 판단 간격 (초, 반응 지연)");
    MEALKIT_FIELD(mealkit::f32, botSpeedScale, 0.95f, "봇 이동 속도 배율");
    MEALKIT_FIELD(mealkit::f32, botChaseDirect, 3.0f, "봇 술래가 길 없이 곧장 쫓는 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, botAttackReach, 0.8f, "봇 술래가 공격하는 거리 (사거리 배율)");
    MEALKIT_FIELD(mealkit::f32, botFleeRadius, 12.0f, "봇 생존자가 도망치기 시작하는 술래와의 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, botFleeDistance, 8.0f, "봇이 도망칠 지점까지 거리 (m)");
    MEALKIT_FIELD(mealkit::u32, botFleeSamples, 8, "도망칠 지점 후보 수");
    MEALKIT_FIELD(mealkit::f32, botWanderRadius, 8.0f, "술래가 멀 때 돌아다니는 거리 (m)");
    MEALKIT_FIELD(mealkit::Ticks, botReaction, mealkit::Ticks::seconds(0.2f), "봇이 젓는 방향이 뒤집힌 뒤 반대로 돌리기까지 (초)");
    MEALKIT_FIELD(mealkit::u32, botSkillMiss, 15, "봇이 반대로 돌리기 체크를 놓치는 확률 (%)");
    MEALKIT_FIELD(mealkit::f32, botKeepTarget, 0.6f, "봇이 가던 가마솥을 이 비율만큼 가깝게 셈 (다른 곳이 확실히 가까울 때만 바꿈)");
    MEALKIT_FIELD(mealkit::f32, botWindowRadius, 4.0f, "도망치는 봇이 창틀·장벽을 쓰는 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, botSight, 30.0f, "봇이 보는 거리 (m, 벽에 가리면 못 봄)");
    MEALKIT_FIELD(mealkit::f32, botHearRadius, 35.0f, "봇 술래가 젓는 가마솥(빛기둥·거품)을 알아채는 거리 (m)");
    MEALKIT_FIELD(mealkit::Ticks, botHearTime, mealkit::Ticks::seconds(6.0f), "타이밍 실패 폭발을 기억하는 시간 (초, 맵 전체)");
    MEALKIT_FIELD(mealkit::f32, botTrackRadius, 10.0f, "봇 술래가 발자국을 따라가기 시작하는 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, botStatueRadius, 12.0f, "조형물 봇이 막으러 가는 술래와의 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, botStatueAhead, 2.0f, "조형물 봇이 서는 곳: 술래 앞 이 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, botKickRadius, 10.0f, "봇 술래가 진행이 있는 가마솥을 걷어차러 가는 거리 (m)");
    MEALKIT_FIELD(mealkit::u32, botPathsPerTick, 2, "틱당 길찾기 수 (슬롯 순서)");
    MEALKIT_FIELD(mealkit::u32, botPathExpand, 16384, "길찾기 한 번에 살펴보는 최대 칸 수");
    MEALKIT_FIELD(mealkit::u32, navReportCells, 24, "맵 점검: 스폰 1에서 못 가는 걷기 영역을 이 칸 수 이상이면 로그에 경고 (0.5 m 칸)");
    MEALKIT_FIELD(mealkit::f32, meshCollisionMinSize, 3.5f, "씬: 모델 충돌을 삼각형 그대로 쓰는 가장 작은 크기 (m, 더 작은 소품은 볼록 껍질)");
    MEALKIT_FIELD(mealkit::u32, pitReach, 3, "맵 점검: 구덩이로 떨어질 수 있는 바닥을 찾는 거리 (칸, 가파른 둑 너비)");
    MEALKIT_FIELD(mealkit::f32, pitProbeHeight, 0.9f, "맵 점검: 구덩이 검사에서 옆 칸으로 쏘는 높이 (바닥 위, 몸 가운데, m)");
};

template <>
const BotTuning& tuningOf<BotTuning>(const World& world);

} // namespace fusetag
