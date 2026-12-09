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
    MEALKIT_FIELD(mealkit::Ticks, matchTime, mealkit::Ticks::seconds(600.0f), "한 판 시간 (초, 화면에 시간은 안 보임)");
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
    // Knockdowns (sim/Players.cpp knock): a pushed or hit survivor flies off as a limp active ragdoll, then stands up
    MEALKIT_FIELD(mealkit::Ticks, knockPushTime, mealkit::Ticks::seconds(1.0f), "밀려 넘어진 생존자가 못 움직이는 시간 (초, 래그돌)");
    MEALKIT_FIELD(mealkit::f32, knockPushUp, 2.5f, "밀 때 위로 띄우는 속도 (m/s, 옆으로는 pushSpeed)");
    MEALKIT_FIELD(mealkit::Ticks, knockHitTime, mealkit::Ticks::seconds(0.8f), "맞아서 넘어진 생존자가 못 움직이는 시간 (초, 그 뒤 hitBoost)");
    MEALKIT_FIELD(mealkit::f32, knockHitSpeed, 7.0f, "맞을 때 날아가는 속도 (m/s, 술래에게서 멀어지는 쪽)");
    MEALKIT_FIELD(mealkit::f32, knockHitUp, 3.0f, "맞을 때 위로 띄우는 속도 (m/s)");
    MEALKIT_FIELD(mealkit::f32, ragdollHeight, 1.6f, "래그돌 키 (m, 캡슐 캐릭터 몸·머리·손발 비율에 맞춤)");
    // Bloodlust (sim/Perks.cpp updateChase, DbD): a long chase without a hit makes the tagger faster, tier by tier
    MEALKIT_FIELD(mealkit::Ticks, bloodlustDelay, mealkit::Ticks::seconds(15.0f), "피의 갈망: 적중 없이 쫓은 시간이 이만큼이면 1단계 (초)");
    MEALKIT_FIELD(mealkit::Ticks, bloodlustInterval, mealkit::Ticks::seconds(10.0f), "피의 갈망: 다음 단계까지 (초)");
    MEALKIT_FIELD(mealkit::u32, bloodlustTiers, 3, "피의 갈망: 최대 단계 (0이면 끔)");
    MEALKIT_FIELD(mealkit::f32, bloodlustStep, 0.05f, "피의 갈망: 단계마다 빨라지는 비율 (0.05 = 5%)");
    // Herbs (stock and refill time are per source: HerbSource scene objects)
    // Herb missions (docs/IMPROVEMENTS_2026-12-09b.md 4.1): a minigame per herb runs on the player's screen and ends in a HerbMission command
    MEALKIT_FIELD(mealkit::Ticks, herbMissionMin, mealkit::Ticks::seconds(2.0f), "약초 미션: 시작부터 결과를 받아들이기까지 최소 시간 (초)");
    MEALKIT_FIELD(mealkit::Ticks, herbMissionMax, mealkit::Ticks::seconds(30.0f), "약초 미션: 이 시간 안에 결과가 없으면 취소 (초)");
    MEALKIT_FIELD(mealkit::Ticks, herbFailStun, mealkit::Ticks::seconds(2.0f), "약초 미션 실패: 못 움직이는 시간 (초, 큰 소리 알림도)");
    MEALKIT_FIELD(mealkit::Ticks, gatherTime, mealkit::Ticks::seconds(5.0f), "봇이 약초 미션을 끝내는 시간 (초, 사람 숙련 시간 x 1.3쯤)");
    MEALKIT_FIELD(mealkit::f32, gatherRange, 1.6f, "채집 거리 (m, 캐릭터 중심과 수급처 사이, 수평)");
    MEALKIT_FIELD(mealkit::Ticks, droppedHerbLife, mealkit::Ticks::seconds(60.0f), "떨어진 약초가 수급처로 돌아가기까지 (초)");
    MEALKIT_FIELD(mealkit::f32, pickupRange, 1.0f, "떨어진 약초를 줍는 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, dropSpread, 0.6f, "약초가 떨어지는 반경 (m)");
    // Cauldrons
    // Stirring (docs/IMPROVEMENTS_2026-12-09b.md 4.2): circle the mouse; every tick circling the right way between the two rates counts
    MEALKIT_FIELD(mealkit::Ticks, stirTime, mealkit::Ticks::seconds(28.0f), "혼자 저어서 탈출하는 시간 (초, 제대로 저은 시간만 셈)");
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
    MEALKIT_FIELD(mealkit::u32, skillGreatBonus, 2, "대성공 보너스 진행도 (stirTime의 %)");
    MEALKIT_FIELD(mealkit::Ticks, skillFailPause, mealkit::Ticks::seconds(3.0f), "체크 실패: 진행이 멈추는 시간 (초, 거품 폭발 + 큰 소리 알림)");
    MEALKIT_FIELD(mealkit::f32, botStirRate, 1.2f, "봇이 젓는 빠르기 (초당 바퀴)");
    MEALKIT_FIELD(mealkit::Ticks, kickTime, mealkit::Ticks::seconds(1.0f), "걷어차기: 누르고 있는 시간 (초)");
    MEALKIT_FIELD(mealkit::f32, kickPenalty, 0.15f, "걷어차인 사람 진행 감소 (stirTime 비율)");
    MEALKIT_FIELD(mealkit::Ticks, kickLockout, mealkit::Ticks::seconds(5.0f), "걷어찬 가마솥을 못 쓰는 시간 (초)");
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
    // Cabinets (sim/Cabinets.cpp): walking in is quiet, running in is faster but loud (4.3)
    MEALKIT_FIELD(mealkit::Ticks, cabinetEnter, mealkit::Ticks::seconds(0.6f), "걸어서 캐비닛 들어가기 (초, 조용)");
    MEALKIT_FIELD(mealkit::Ticks, cabinetEnterFast, mealkit::Ticks::seconds(0.35f), "달리며 캐비닛 들어가기 (초, 큰 소리 알림)");
    MEALKIT_FIELD(mealkit::Ticks, cabinetExit, mealkit::Ticks::seconds(0.5f), "캐비닛에서 천천히 나오기 (초, 조용)");
    MEALKIT_FIELD(mealkit::Ticks, cabinetExitFast, mealkit::Ticks::seconds(0.3f), "달리기를 누른 채 나오기 (초, 큰 소리 알림)");
    MEALKIT_FIELD(mealkit::Ticks, cabinetLock, mealkit::Ticks::seconds(3.0f), "나온 캐비닛에 다시 들어가기까지 (초)");
    // Loud noise notifications (DbD): where a noise was, shown to taggers through walls
    MEALKIT_FIELD(mealkit::Ticks, noiseLife, mealkit::Ticks::seconds(2.0f), "큰 소리 알림이 술래에게 보이는 시간 (초)");
    // Perk geometry (docs/IMPROVEMENTS_2026-12-09b.md 5.2)
    MEALKIT_FIELD(mealkit::f32, darkBelow, -1.0f, "어둠 친화: 이 높이보다 아래면 지하 (m)");
    MEALKIT_FIELD(mealkit::f32, darkRoof, 8.0f, "어둠 친화: 머리 위 이 거리 안에 막힌 곳이 있으면 실내 (m)");
    MEALKIT_FIELD(mealkit::f32, chaseRange, 18.0f, "추격자: 이 거리 안에서 보이는 생존자가 있으면 추격 중 (m)");
    MEALKIT_FIELD(mealkit::Ticks, cabinetOpen, mealkit::Ticks::seconds(2.0f), "술래가 캐비닛 열기 (초)");
    MEALKIT_FIELD(mealkit::f32, cabinetRange, 1.4f, "캐비닛 문 앞에서 쓸 수 있는 거리 (m)");
    // Magic barriers (sim/Barriers.cpp)
    MEALKIT_FIELD(mealkit::Ticks, barrierRaise, mealkit::Ticks::seconds(0.3f), "장벽 세우기 (초)");
    MEALKIT_FIELD(mealkit::Ticks, barrierStun, mealkit::Ticks::seconds(2.0f), "장벽 자리에 있던 술래 기절 (초)");
    MEALKIT_FIELD(mealkit::Ticks, barrierPass, mealkit::Ticks::seconds(1.2f), "생존자가 장벽 지나가기 (초)");
    MEALKIT_FIELD(mealkit::Ticks, barrierBreak, mealkit::Ticks::seconds(2.34f), "술래가 장벽 부수기 (초)");
    MEALKIT_FIELD(mealkit::f32, barrierReach, 1.4f, "장벽 면에서 쓸 수 있는 거리 (m)");
    // Escape and statues
    MEALKIT_FIELD(mealkit::Ticks, statueChoiceTime, mealkit::Ticks::seconds(5.0f), "조형물 고르는 시간 (초, 지나면 첫 번째)");
    MEALKIT_FIELD(mealkit::f32, statueMass, 30.0f, "조형물 질량 (kg, 가벼워서 밀린다)");
    // Pushing (sim/Push.cpp): a survivor taps the primary button with nothing to interact with
    MEALKIT_FIELD(mealkit::f32, pushRange, 1.2f, "밀기 거리 (m, 캐릭터 중심 사이)");
    MEALKIT_FIELD(mealkit::f32, pushArc, 0.5f, "밀기 범위 (바라보는 방향과의 cos, 0.5 = 좌우 60도)");
    MEALKIT_FIELD(mealkit::f32, pushSpeed, 6.0f, "미는 속도 (m/s, 80kg 캐릭터 기준: 가벼운 것은 √(80/질량)배)");
    MEALKIT_FIELD(mealkit::Ticks, pushCooldown, mealkit::Ticks::seconds(1.5f), "밀기 쿨타임 (초)");
    // Falls (sim/Perks.cpp landed): landing from a height stiffens for a moment, growing with the height
    // (docs/IMPROVEMENTS_2026-12-09c/03_CHARACTER.md 8): none below fallStunHeight, then a straight line up to fallStunHeightLong, capped there
    MEALKIT_FIELD(mealkit::f32, fallStunHeight, 0.8f, "착지 경직이 생기기 시작하는 낙하 높이 (m)");
    MEALKIT_FIELD(mealkit::Ticks, fallStunTime, mealkit::Ticks::seconds(0.15f), "가장 짧은 낙하 경직 (초, 위 높이일 때)");
    MEALKIT_FIELD(mealkit::f32, fallStunHeightLong, 4.0f, "낙하 경직이 가장 길어지는 높이 (m)");
    MEALKIT_FIELD(mealkit::Ticks, fallStunTimeLong, mealkit::Ticks::seconds(0.9f), "가장 긴 낙하 경직 (초, 상한)");
    MEALKIT_FIELD(mealkit::f32, fallStunTaggerMul, 1.2f, "술래의 낙하 경직 배율 (생존자 대비)");
    MEALKIT_FIELD(mealkit::f32, breakfallStunCut, 0.75f, "Breakfall: 낙하 경직이 줄어드는 비율 (0.75 = 75% 감소)");
    // Information and perks (sim/Info.cpp, sim/Perks.cpp)
    MEALKIT_FIELD(mealkit::f32, terrorRadius, 24.0f, "공포 반경 (m, 생존자에게 심장 박동)");
    MEALKIT_FIELD(mealkit::Ticks, footprintLife, mealkit::Ticks::seconds(7.0f), "발자국이 보이는 시간 (초, 술래만)");
    MEALKIT_FIELD(mealkit::Ticks, footprintEvery, mealkit::Ticks::seconds(0.3f), "달리는 생존자가 발자국을 남기는 간격 (초)");
    MEALKIT_FIELD(mealkit::Ticks, exhaustTime, mealkit::Ticks::seconds(40.0f), "탈진 (초, 달리는 동안은 줄지 않음)");
    // Speeds (m/s; move.speed is only the engine's reference, these are what characters run at)
    MEALKIT_FIELD(mealkit::f32, speedScale, 1.011f, "모든 캐릭터 이동 속도 배율 (아래 속도 전부에 곱함)");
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
    MEALKIT_FIELD(mealkit::u32, spawnRoundStep, 3, "라운드마다 시작 지점을 몇 칸씩 옮기는지 (지점 수와 서로소면 모두 돌아감)");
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
    MEALKIT_FIELD(mealkit::Ticks, botReaction, mealkit::Ticks::seconds(0.2f), "봇이 젓는 방향이 뒤집힌 뒤 반대로 돌리기까지 (초)");
    MEALKIT_FIELD(mealkit::u32, botSkillMiss, 15, "봇이 반대로 돌리기 체크를 놓치는 확률 (%)");
    MEALKIT_FIELD(mealkit::f32, botKeepTarget, 0.6f, "봇이 가던 수급처를 이 비율만큼 가깝게 셈 (다른 곳이 확실히 가까울 때만 바꿈)");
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
    MEALKIT_FIELD(mealkit::u32, botPathExpand, 16384, "길찾기 한 번에 살펴보는 최대 칸 수");
    MEALKIT_FIELD(bool, navDebug, false, "봇 경로 그리기 (디버그)");
    // Scene
    MEALKIT_FIELD(mealkit::f32, solidFriction, 0.8f, "씬 충돌 물체 마찰");
};

} // namespace fusetag
