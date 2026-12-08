#pragma once

#include "mealkit/core/Math.h"
#include "mealkit/core/Reflect.h"
#include "mealkit/session/Session.h"
#include "mealkit/sim/Movement.h"
#include "mealkit/sim/NavGrid.h"

// Game tuning values: assets/game.tuning (edited in the editor [Tuning] panel). The World copies it at match start and reads it as world.tuning.
// In multiplayer it's fixed at match start and goes into the content hash (peers using different values are rejected).
// Values that differ per map go in scene objects (sim/Objects.h), display-only values in view/ViewTuning.h (engine docs/CODING_MODEL.md "Where to put numbers").
// Keys follow docs/DESIGN.md "Tuning keys" (rules v2).
namespace fusetag {

MEALKIT_STRUCT(Tuning) {
    // Match (source module matchflow/sim/MatchFlow.h): one round, ends when no survivors are left or time runs out
    MEALKIT_FIELD(mealkit::Ticks, countdown, mealkit::Ticks::seconds(3.0f), "시작 카운트다운 (초, 0이면 없음)");
    MEALKIT_FIELD(mealkit::Ticks, roundEndDelay, mealkit::Ticks::seconds(4.0f), "판이 끝나고 결과까지 (초)");
    MEALKIT_FIELD(mealkit::u32, rounds, 1, "판 수");
    MEALKIT_FIELD(mealkit::u32, minPlayers, 1, "이만큼 모일 때까지 대기");
    MEALKIT_FIELD(mealkit::u32, botFill, 8, "봇으로 채울 인원 (사람 포함, 최대 8)");
    MEALKIT_FIELD(mealkit::Ticks, matchTime, mealkit::Ticks::seconds(720.0f), "한 판 시간 (초)");
    MEALKIT_FIELD(mealkit::u32, endgameSurvivors, 2, "막판 단축: 남은 생존자가 이 이하가 되면");
    MEALKIT_FIELD(mealkit::Ticks, endgameTime, mealkit::Ticks::seconds(180.0f), "막판 단축: 남은 시간을 이만큼으로 (초)");
    MEALKIT_FIELD(mealkit::u32, taggerCount, 2, "술래 수");
    MEALKIT_FIELD(mealkit::Ticks, startHold, mealkit::Ticks::seconds(3.0f), "시작 술래가 묶여 있는 시간 (초)");
    // Survivor states
    MEALKIT_FIELD(mealkit::Ticks, vulnerableToHealthy, mealkit::Ticks::seconds(40.0f), "취약 → 건강 (초)");
    MEALKIT_FIELD(mealkit::Ticks, downedToVulnerable, mealkit::Ticks::seconds(20.0f), "기절 → 취약 (초)");
    MEALKIT_FIELD(mealkit::u32, healMultiplier, 3, "치료 중 회복 배수 (여러 명이 도와도 이 배수)");
    MEALKIT_FIELD(mealkit::f32, healRange, 1.5f, "치료 거리 (m, 캐릭터 중심 사이)");
    // Role swap (grabbing a downed survivor)
    MEALKIT_FIELD(mealkit::Ticks, swapHoldTime, mealkit::Ticks::seconds(1.0f), "교체: 기절자 옆에서 누르고 있는 시간 (초)");
    MEALKIT_FIELD(mealkit::f32, swapRange, 1.5f, "교체 거리 (m)");
    MEALKIT_FIELD(mealkit::Ticks, tagHold, mealkit::Ticks::seconds(3.0f), "새 술래가 묶여 있는 시간 (초)");
    MEALKIT_FIELD(mealkit::f32, escapeBoost, 1.5f, "교체 직후 새 생존자 속도 배율");
    MEALKIT_FIELD(mealkit::Ticks, escapeBoostTime, mealkit::Ticks::seconds(3.0f), "교체 직후 빨라지는 시간 (초)");
    MEALKIT_FIELD(mealkit::Ticks, tagBackImmunity, mealkit::Ticks::seconds(10.0f), "새 술래에게 공격받지 않는 시간 (초)");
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
    // Herbs (stock and refill time are per source: HerbSource scene objects)
    MEALKIT_FIELD(mealkit::Ticks, gatherTime, mealkit::Ticks::seconds(4.0f), "채집: 수급처에서 누르고 있는 시간 (초)");
    MEALKIT_FIELD(mealkit::f32, gatherRange, 1.6f, "채집 거리 (m, 캐릭터 중심과 수급처 사이, 수평)");
    MEALKIT_FIELD(mealkit::Ticks, droppedHerbLife, mealkit::Ticks::seconds(60.0f), "떨어진 약초가 수급처로 돌아가기까지 (초)");
    MEALKIT_FIELD(mealkit::f32, pickupRange, 1.0f, "떨어진 약초를 줍는 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, dropSpread, 0.6f, "약초가 떨어지는 반경 (m)");
    // Cauldrons
    MEALKIT_FIELD(mealkit::Ticks, stirTime, mealkit::Ticks::seconds(14.0f), "혼자 저어서 탈출하는 시간 (초)");
    MEALKIT_FIELD(mealkit::f32, cauldronRange, 1.8f, "가마솥을 젓고 걷어차는 거리 (m)");
    MEALKIT_FIELD(mealkit::Ticks, skillCheckMin, mealkit::Ticks::seconds(5.0f), "타이밍 입력 간격 최소 (초)");
    MEALKIT_FIELD(mealkit::Ticks, skillCheckMax, mealkit::Ticks::seconds(9.0f), "타이밍 입력 간격 최대 (초)");
    MEALKIT_FIELD(mealkit::Ticks, skillWarn, mealkit::Ticks::seconds(0.6f), "타이밍 입력 예고: 링이 뜨고 바늘이 출발하기까지 (초, 이 동안 누른 키는 무시)");
    MEALKIT_FIELD(mealkit::Ticks, skillNeedle, mealkit::Ticks::seconds(1.6f), "바늘이 한 바퀴 도는 시간 (초)");
    MEALKIT_FIELD(mealkit::Ticks, skillZone, mealkit::Ticks::seconds(0.26f), "성공 구역 길이 (초, 바늘 기준)");
    MEALKIT_FIELD(mealkit::u32, skillZoneFrom, 40, "성공 구역이 시작할 수 있는 가장 이른 위치 (바늘 한 바퀴의 %)");
    MEALKIT_FIELD(mealkit::u32, skillZoneTo, 85, "성공 구역이 시작할 수 있는 가장 늦은 위치 (바늘 한 바퀴의 %)");
    MEALKIT_FIELD(mealkit::Ticks, skillGreat, mealkit::Ticks::seconds(0.06f), "대성공 구간 길이 (초, 성공 구역 앞쪽)");
    MEALKIT_FIELD(mealkit::u32, skillGreatBonus, 2, "대성공 보너스 진행도 (stirTime의 %)");
    MEALKIT_FIELD(mealkit::Ticks, skillFailPause, mealkit::Ticks::seconds(3.0f), "타이밍 실패: 진행이 멈추는 시간 (초)");
    MEALKIT_FIELD(mealkit::Ticks, kickTime, mealkit::Ticks::seconds(1.0f), "걷어차기: 누르고 있는 시간 (초)");
    MEALKIT_FIELD(mealkit::f32, kickPenalty, 0.15f, "걷어차인 사람 진행 감소 (stirTime 비율)");
    MEALKIT_FIELD(mealkit::Ticks, kickLockout, mealkit::Ticks::seconds(5.0f), "걷어찬 가마솥을 못 쓰는 시간 (초)");
    // Windows (sim/Windows.cpp)
    MEALKIT_FIELD(mealkit::Ticks, vaultRun, mealkit::Ticks::seconds(0.9f), "생존자가 달리며 넘기 (초, 소리 큼)");
    MEALKIT_FIELD(mealkit::Ticks, vaultWalk, mealkit::Ticks::seconds(1.6f), "생존자가 걸으며·앉아서 넘기 (초)");
    MEALKIT_FIELD(mealkit::Ticks, vaultTagger, mealkit::Ticks::seconds(1.7f), "술래가 넘기 (초)");
    MEALKIT_FIELD(mealkit::f32, vaultReach, 1.2f, "창틀 면에서 넘기 시작할 수 있는 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, vaultHeight, 0.6f, "넘을 때 떠오르는 높이 (m)");
    // Cabinets (sim/Cabinets.cpp)
    MEALKIT_FIELD(mealkit::Ticks, cabinetEnter, mealkit::Ticks::seconds(1.0f), "캐비닛 들어가기 (초)");
    MEALKIT_FIELD(mealkit::Ticks, cabinetExit, mealkit::Ticks::seconds(1.0f), "캐비닛 나오기 (초)");
    MEALKIT_FIELD(mealkit::Ticks, cabinetOpen, mealkit::Ticks::seconds(2.0f), "술래가 캐비닛 열기 (초)");
    MEALKIT_FIELD(mealkit::f32, cabinetRange, 1.4f, "캐비닛 문 앞에서 쓸 수 있는 거리 (m)");
    // Magic barriers (sim/Barriers.cpp)
    MEALKIT_FIELD(mealkit::Ticks, barrierRaise, mealkit::Ticks::seconds(0.3f), "장벽 세우기 (초)");
    MEALKIT_FIELD(mealkit::Ticks, barrierStun, mealkit::Ticks::seconds(2.0f), "장벽 자리에 있던 술래 기절 (초)");
    MEALKIT_FIELD(mealkit::Ticks, barrierPass, mealkit::Ticks::seconds(1.2f), "생존자가 장벽 지나가기 (초)");
    MEALKIT_FIELD(mealkit::Ticks, barrierBreak, mealkit::Ticks::seconds(2.5f), "술래가 장벽 부수기 (초)");
    MEALKIT_FIELD(mealkit::f32, barrierReach, 1.4f, "장벽 면에서 쓸 수 있는 거리 (m)");
    // Escape and statues
    MEALKIT_FIELD(mealkit::Ticks, statueChoiceTime, mealkit::Ticks::seconds(5.0f), "조형물 고르는 시간 (초, 지나면 첫 번째)");
    MEALKIT_FIELD(mealkit::f32, statueMass, 30.0f, "조형물 질량 (kg, 가벼워서 밀린다)");
    // Information and perks (sim/Info.cpp, sim/Perks.cpp)
    MEALKIT_FIELD(mealkit::f32, terrorRadius, 24.0f, "공포 반경 (m, 생존자에게 심장 박동)");
    MEALKIT_FIELD(mealkit::Ticks, footprintLife, mealkit::Ticks::seconds(7.0f), "발자국이 보이는 시간 (초, 술래만)");
    MEALKIT_FIELD(mealkit::Ticks, footprintEvery, mealkit::Ticks::seconds(0.3f), "달리는 생존자가 발자국을 남기는 간격 (초)");
    MEALKIT_FIELD(mealkit::Ticks, exhaustTime, mealkit::Ticks::seconds(40.0f), "탈진 (초, 달리는 동안 안 줄어듦)");
    // Speeds (m/s; move.speed is only the engine's reference, these are what characters run at)
    MEALKIT_FIELD(mealkit::f32, survivorRun, 4.0f, "생존자 달리기 (m/s, 기본 이동)");
    MEALKIT_FIELD(mealkit::f32, walk, 2.26f, "걷기 (m/s)");
    MEALKIT_FIELD(mealkit::f32, crouch, 1.13f, "앉기 (m/s)");
    MEALKIT_FIELD(mealkit::f32, crawl, 0.7f, "기절해서 기어가기 (m/s)");
    MEALKIT_FIELD(mealkit::f32, taggerSpeed, 4.6f, "술래 (m/s)");
    MEALKIT_FIELD(mealkit::f32, statueSpeed, 3.0f, "조형물 (m/s)");
    // Characters (engine movement modes, mealkit/sim/Movement.h)
    MEALKIT_FIELD(mealkit::sim::MoveTuning, move, {}, "이동");
    MEALKIT_FIELD(mealkit::Vec3, gravity, (mealkit::Vec3{0.0f, -20.0f, 0.0f}), "중력 (m/s²)");
    MEALKIT_FIELD(mealkit::f32, pawnHalfHeight, 0.9f, "캐릭터 반 높이 (m)");
    MEALKIT_FIELD(mealkit::f32, pawnRadius, 0.45f, "캐릭터 반지름 (m)");
    MEALKIT_FIELD(mealkit::f32, pawnMass, 80.0f, "캐릭터 질량 (kg)");
    MEALKIT_FIELD(mealkit::f32, spawnSpacing, 1.2f, "스폰 지점보다 많을 때 옆으로 비켜 서는 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, fallHeight, -20.0f, "이 높이 아래로 떨어지면 리스폰 (m)");
    MEALKIT_FIELD(mealkit::Ticks, respawn, mealkit::Ticks::seconds(1.5f), "리스폰 대기 (초)");
    MEALKIT_FIELD(mealkit::f32, landSpeed, 6.0f, "착지 이벤트를 내는 최소 낙하 속도 (m/s)");
    MEALKIT_FIELD(mealkit::f32, impactSpeed, 3.0f, "부딪힘 이벤트를 내는 최소 속도 (m/s)");
    MEALKIT_FIELD(mealkit::u32, impactsPerTick, 4, "틱당 부딪힘 이벤트 수 (센 것부터)");
    // Bots (nav grid paths)
    MEALKIT_FIELD(mealkit::Ticks, botThink, mealkit::Ticks::seconds(0.4f), "봇 판단 간격 (초, 반응 지연)");
    MEALKIT_FIELD(mealkit::f32, botSpeedScale, 0.95f, "봇 이동 속도 배율");
    MEALKIT_FIELD(mealkit::f32, botChaseDirect, 3.0f, "봇 술래가 길 없이 곧장 쫓는 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, botAttackReach, 0.8f, "봇 술래가 공격하는 거리 (사거리 배율)");
    MEALKIT_FIELD(mealkit::f32, botFleeRadius, 12.0f, "봇 생존자가 도망치기 시작하는 술래와의 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, botFleeDistance, 8.0f, "봇이 도망칠 지점까지 거리 (m)");
    MEALKIT_FIELD(mealkit::u32, botFleeSamples, 8, "도망칠 지점 후보 수");
    MEALKIT_FIELD(mealkit::f32, botWanderRadius, 8.0f, "술래가 멀 때 돌아다니는 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, botHealRadius, 15.0f, "봇이 치료하러 가는 다친 동료와의 거리 (m)");
    MEALKIT_FIELD(mealkit::Ticks, botReaction, mealkit::Ticks::seconds(0.1f), "봇이 성공 구역에 들어온 바늘에 반응하기까지 (초)");
    MEALKIT_FIELD(mealkit::u32, botSkillMiss, 15, "봇이 타이밍 입력을 틀리는 확률 (%)");
    MEALKIT_FIELD(mealkit::f32, botWindowRadius, 4.0f, "도망치는 봇이 창틀·장벽을 쓰는 거리 (m)");
    MEALKIT_FIELD(mealkit::u32, botHideChance, 25, "도망칠 때 근처 캐비닛에 숨는 확률 (%, 판단마다)");
    MEALKIT_FIELD(mealkit::Ticks, botHideTime, mealkit::Ticks::seconds(8.0f), "봇이 캐비닛에 숨어 있는 시간 (초)");
    MEALKIT_FIELD(mealkit::f32, botCabinetRadius, 5.0f, "봇 술래가 지나가며 여는 캐비닛 거리 (m)");
    MEALKIT_FIELD(mealkit::Ticks, botCabinetRecheck, mealkit::Ticks::seconds(20.0f), "봇 술래가 같은 캐비닛을 다시 열기까지 (초)");
    MEALKIT_FIELD(mealkit::f32, botSight, 30.0f, "봇이 보는 거리 (m, 벽에 가리면 못 봄)");
    MEALKIT_FIELD(mealkit::f32, botHearRadius, 35.0f, "봇 술래가 젓는 가마솥(빛기둥·거품)을 알아채는 거리 (m)");
    MEALKIT_FIELD(mealkit::Ticks, botHearTime, mealkit::Ticks::seconds(6.0f), "타이밍 실패 폭발을 기억하는 시간 (초, 맵 전체)");
    MEALKIT_FIELD(mealkit::f32, botTrackRadius, 10.0f, "봇 술래가 발자국을 따라가기 시작하는 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, botStatueRadius, 12.0f, "조형물 봇이 막으러 가는 술래와의 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, botStatueAhead, 2.0f, "조형물 봇이 서는 곳: 술래 앞 이 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, botKickRadius, 10.0f, "봇 술래가 젓는 가마솥으로 가는 거리 (m)");
    MEALKIT_FIELD(mealkit::sim::NavBakeSettings, nav, {}, "길찾기 그리드");
    MEALKIT_FIELD(mealkit::u32, botPathsPerTick, 2, "틱당 길찾기 수 (슬롯 순서)");
    MEALKIT_FIELD(mealkit::u32, botPathExpand, 4096, "길찾기 한 번에 살펴보는 최대 칸 수");
    MEALKIT_FIELD(bool, navDebug, false, "봇 경로 그리기 (디버그)");
    // Scene
    MEALKIT_FIELD(mealkit::f32, solidFriction, 0.8f, "씬 충돌 물체 마찰");
};

} // namespace fusetag
