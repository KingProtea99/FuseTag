#pragma once

#include "mealkit/asset/ModelCache.h"
#include "mealkit/core/Composition.h"
#include "mealkit/core/Math.h"
#include "mealkit/core/Random.h"
#include "mealkit/session/Session.h"
#include "mealkit/physics/PhysicsWorld.h"
#include "mealkit/scene/Scene.h"
#include "matchflow/sim/MatchFlow.h" // source module modules/matchflow
#include "mealkit/sim/Movement.h"
#include "mealkit/sim/NavGrid.h"
#include "mealkit/sim/Pool.h"
#include "mealkit/sim/TickEvents.h"
#include "mealkit/sim/TickTimer.h"
#include "objects/sim/Objects.h"
#include "sim/Loadout.h"
#include "sim/Objects.h"
#include "sim/Tables.h"
#include "sim/Tuning.h"

#include <vector>

// Deterministic simulation of asymmetric tag, rules v2 (physics: Jolt; docs/DESIGN.md, docs/RULES_V2.md).
// Two taggers hunt six survivors. A tagger's hits make a survivor vulnerable, then downed; grabbing a downed survivor swaps
// the two players' roles. Survivors gather their form's three herbs and stir a cauldron alone to escape (and become a movable
// statue); the match ends when no survivors are left or after matchTime.
// Empty seats are bots: their slots are driven by sim/Bots.cpp, so every peer runs the same bots.
// sim/ folder rules (checked by SimCheck at build time): no CRT trig, real time, rand, renderer/platform headers, or mutable global state.
// State is declared with MEALKIT_FIELD: the hash (desync detection), snapshots (rewind/shadow simulation), and the editor [State] panel use it as is.
namespace fusetag {

using mealkit::f32;
using mealkit::i8;
using mealkit::i32;
using mealkit::u32;
using mealkit::u64;
using mealkit::u8;
using mealkit::Vec3;
using mealkit::sim::Id;
using mealkit::sim::TickTimer;

// Buttons held this tick (docs/DBD_OVERHAUL.md 6.4). The same button means different things by role, decided here in sim/, never
// in the view: a role swap on a tick then can't cross the inputs.
//   Primary:   survivor = hold work (heal, gather, stir, kick a cauldron); tagger = attack (held = lunge)
//   Secondary: tagger = set ability
//   Fast:      Space, a press latched until the next tick (survivor: timing check; vault, cabinet and barrier start). FastHeld: Space is down
//              (holds that go on while it stays down: tagger grab, cauldron kick, barrier raise/break; windows and cabinets start on either)
//   Perk:      E, a press latched until the next tick: activated perks (Dead Hard)
//   Run:       survivors walk unless this is held (walking = quiet, no footprints); taggers always move at their own speed
inline constexpr u8 kButtonRun = 1;
inline constexpr u8 kButtonCrouch = 2;
inline constexpr u8 kButtonPrimary = 4;
inline constexpr u8 kButtonSecondary = 8;
inline constexpr u8 kButtonFast = 16;
inline constexpr u8 kButtonFastHeld = 32;
inline constexpr u8 kButtonPerk = 64;
inline constexpr u8 kButtonAuto = 0x80; // the bot AI drives this player (--bot, headless tests); part of the input, so deterministic
inline constexpr u8 kButtonQuick = kButtonFast | kButtonFastHeld; // "Space": the quick actions and holds

inline constexpr u32 kNoSlot = 0xFFFFFFFFu;
inline constexpr u32 kBotPathPoints = 12; // waypoints kept per bot (a longer path is searched again later)
inline constexpr u32 kMaxStock = 8;       // herbs a source can hold at once (refill timers per missing one)
inline constexpr u32 kStatueChoices = 3;  // statue looks offered on escape
inline constexpr u32 kMaxSources = 24;    // HerbSource objects a scene may have (more are skipped)
inline constexpr u32 kMaxDecor = 24;       // StatueSpot objects a scene may have (movable decoration statues)
inline constexpr u32 kMaxCauldrons = 8;   // Cauldron objects a scene may have
inline constexpr u32 kMaxWindows = 48;    // Window objects a scene may have
inline constexpr u32 kMaxCabinets = 32;   // Cabinet objects a scene may have
inline constexpr u32 kMaxBarriers = 16;   // Barrier objects a scene may have

// Player input sent over the network (8 bytes). The client turns the camera-relative stick into a quantized world direction,
// and sends where the camera looks (flat) as the aim.
struct GameInput {
    i8 moveX = 0; // -127..127
    i8 moveZ = 0;
    u8 buttons = 0;
    i8 aimX = 0; // camera forward on the ground plane, -127..127 (0, 0 = keep the last aim)
    i8 aimZ = 0;
    i8 stirTurn = 0; // while stirring: how far the mouse circled this tick (kStirTurnUnit degrees, + = clockwise on screen)
    u8 reserved[2] = {};
};
inline constexpr mealkit::f32 kStirTurnUnit = 2.0f; // degrees per GameInput::stirTurn step
static_assert(sizeof(GameInput) == mealkit::session::kInputBytes);

MEALKIT_ENUM(Role, u8, Survivor, Tagger, Escaped);
MEALKIT_ENUM(Health, u8, Healthy, Vulnerable, Downed);
// A hold interaction in progress (interact held). Healers, gatherers, stirrers and cabinet/barrier users stand still; a grabbing or
// kicking player may move (leaving the range cancels). Vault and Pass are scripted moves that finish once started (sim/Windows.cpp,
// sim/Barriers.cpp); Enter/Leave/Open are cabinet holds (sim/Cabinets.cpp)
MEALKIT_ENUM(Action, u8, None, Heal, Grab, Gather, Stir, Kick, Vault, Enter, Leave, Open, Raise, Pass, Break);
MEALKIT_ENUM(BarrierState, u8, Down, Raised, Broken);

// A glowing footprint left by a running survivor (sim/Info.cpp). Taggers see it for `life` ticks (Hunter's Eye: longer)
MEALKIT_STRUCT(Footprint) {
    MEALKIT_FIELD(Vec3, position, {}, "위치 (바닥)");
    MEALKIT_FIELD(u32, owner, kNoSlot, "남긴 생존자");
    MEALKIT_FIELD(Vec3, heading, {}, "가던 방향 (수평 단위 벡터: 발자국 그림의 방향)");
    MEALKIT_FIELD(u32, born, 0, "남긴 틱");
    MEALKIT_FIELD(u32, life, 0, "보이는 틱 (Lightweight면 짧음)");
};

// Tagger abilities in the world (sim/Abilities.cpp)
MEALKIT_STRUCT(FireWall) {
    MEALKIT_FIELD(Vec3, center, {}, "가운데");
    MEALKIT_FIELD(Vec3, facing, (Vec3{0.0f, 0.0f, 1.0f}), "벽이 마주 보는 방향 (세운 술래가 바라본 방향)");
    MEALKIT_FIELD(Vec3, halfExtents, {}, "반 크기 (x = 폭, y = 높이, z = 두께; facing 기준)");
    MEALKIT_FIELD(mealkit::physics::BodyId, body, mealkit::physics::kInvalidBody, "물리 바디");
    MEALKIT_FIELD(TickTimer, expires, {}, "사라지는 때");
};
MEALKIT_STRUCT(FrostZone) {
    MEALKIT_FIELD(Vec3, center, {}, "가운데");
    MEALKIT_FIELD(f32, radius, 0.0f, "반지름 (m)");
    MEALKIT_FIELD(f32, slow, 0.0f, "생존자 속도 감소 비율");
    MEALKIT_FIELD(TickTimer, expires, {}, "사라지는 때");
};
MEALKIT_STRUCT(Vine) {
    MEALKIT_FIELD(Vec3, position, {}, "위치");
    MEALKIT_FIELD(Vec3, direction, {}, "날아가는 방향 (길이 1)");
    MEALKIT_FIELD(f32, speed, 0.0f, "속도 (m/s)");
    MEALKIT_FIELD(f32, left, 0.0f, "남은 거리 (m)");
    MEALKIT_FIELD(f32, radius, 0.0f, "맞는 거리 (m)");
    MEALKIT_FIELD(u32, rootTicks, 0, "속박 시간 (틱)");
    MEALKIT_FIELD(u32, owner, kNoSlot, "던진 술래");
};

// Mirror set's Decoy (sim/Abilities.cpp): a fake tagger running straight ahead; it stops at a wall and is gone at `expires`. The view draws it
// as the tagger and survivors hear its heartbeat
MEALKIT_STRUCT(Decoy) {
    MEALKIT_FIELD(Vec3, position, {}, "위치 (몸 가운데)");
    MEALKIT_FIELD(Vec3, direction, {}, "달리는 방향 (길이 1)");
    MEALKIT_FIELD(f32, speed, 0.0f, "속도 (m/s, 벽에 막히면 0)");
    MEALKIT_FIELD(TickTimer, expires, {}, "사라지는 때");
    MEALKIT_FIELD(u32, owner, kNoSlot, "만든 술래");
};

// A window from the scene (VaultWindow object, axis-aligned): a sill that blocks, crossed only by vaulting along `axis`
MEALKIT_STRUCT(WindowSpot) {
    MEALKIT_FIELD(Vec3, center, {}, "가운데");
    MEALKIT_FIELD(Vec3, axis, (Vec3{0.0f, 0.0f, 1.0f}), "넘는 방향 (수평, 길이 1)");
    MEALKIT_FIELD(f32, halfWidth, 1.0f, "넘을 수 있는 폭의 반 (m)");
    MEALKIT_FIELD(f32, halfDepth, 0.2f, "두께의 반 (m)");
    MEALKIT_FIELD(f32, top, 1.0f, "창틀 윗면 높이 (m)");
    MEALKIT_FIELD(u32, user, kNoSlot, "넘는 사람 (한 번에 한 명)");
    MEALKIT_FIELD(TickTimer, sealed, {}, "봉인의 창틀: 못 넘는 동안");
    MEALKIT_FIELD(TickTimer, sealCooldown, {}, "봉인의 창틀: 다시 봉인되기까지");
    MEALKIT_FIELD(u32, streakSlot, kNoSlot, "창틀 봉쇄: 마지막으로 넘은 생존자");
    MEALKIT_FIELD(u32, streak, 0, "창틀 봉쇄: 그 생존자가 연달아 넘은 수");
    MEALKIT_FIELD(TickTimer, streakTime, {}, "창틀 봉쇄: 연달아 넘은 것으로 치는 남은 시간");
    MEALKIT_FIELD(TickTimer, blocked, {}, "창틀 봉쇄: 생존자가 못 넘는 동안");
};

// A cabinet from the scene (Cabinet object, axis-aligned box that blocks): one survivor hides inside; the door faces `front`
MEALKIT_STRUCT(CabinetSpot) {
    MEALKIT_FIELD(Vec3, center, {}, "가운데");
    MEALKIT_FIELD(Vec3, front, (Vec3{0.0f, 0.0f, 1.0f}), "문 쪽 (수평, 길이 1)");
    MEALKIT_FIELD(f32, halfDepth, 0.4f, "문 방향 두께의 반 (m)");
    MEALKIT_FIELD(f32, floor, 0.0f, "바닥 높이 (m)");
    MEALKIT_FIELD(u32, occupant, kNoSlot, "안에 숨은 사람");
    MEALKIT_FIELD(u32, user, kNoSlot, "들어가는/나오는/여는 중인 사람");
    MEALKIT_FIELD(u32, openedAt, 0, "마지막으로 열린 틱 + 1 (봇 기억)");
    MEALKIT_FIELD(TickTimer, lock, {}, "막 나온 캐비닛: 다시 들어갈 수 없는 동안");
};

// A loud noise notification (fast vault, running into a cabinet, a failed herb mission ...): taggers see where it was for noiseLife
MEALKIT_STRUCT(NoiseSpot) {
    MEALKIT_FIELD(Vec3, position, {}, "위치");
    MEALKIT_FIELD(u32, born, 0, "난 틱 + 1 (0이면 빈 칸)");
    MEALKIT_FIELD(u32, slot, kNoSlot, "소리 낸 사람");
};
inline constexpr u32 kMaxNoises = 8;

// A magic barrier from the scene (Barrier object, axis-aligned area across a passage). Raised: a static body only survivors cross
// (by passing through); taggers break it once
MEALKIT_STRUCT(BarrierSpot) {
    MEALKIT_FIELD(Vec3, center, {}, "가운데");
    MEALKIT_FIELD(Vec3, halfExtents, {}, "반 크기");
    MEALKIT_FIELD(Vec3, axis, (Vec3{0.0f, 0.0f, 1.0f}), "지나가는 방향 (수평, 길이 1)");
    MEALKIT_FIELD(BarrierState, state, BarrierState::Down, "상태");
    MEALKIT_FIELD(mealkit::physics::BodyId, body, mealkit::physics::kInvalidBody, "세워졌을 때의 물리 바디");
    MEALKIT_FIELD(u32, user, kNoSlot, "세우는/부수는 중인 사람");
    MEALKIT_FIELD(TickTimer, sealed, {}, "봉인 쪽지: 생존자가 세우거나 지나갈 수 없는 동안");
};

// What a bot is doing (sim/Bots.cpp): botTarget is a player slot (Chase, Grab, Heal), a source (Gather), a cauldron (Stir)
// (Stir, Kick), a dropped herb's pool slot (Pickup), a window (Vault), a cabinet (Hide, Open) or a barrier (Raise, Pass, Break)
MEALKIT_ENUM(BotTask, u8, Wander, Flee, Chase, Grab, Heal, Gather, Stir, Pickup, Kick, Vault, Hide, Open, Raise, Pass, Break, Investigate, Track, Block);

// A herb source from the scene (HerbSource object). Each gatherer plays their own mission (no shared progress)
MEALKIT_STRUCT(HerbSpot) {
    MEALKIT_FIELD(Vec3, position, {}, "위치");
    MEALKIT_FIELD(u32, herb, 0, "약초 (herbs.table 행 번호)");
    MEALKIT_FIELD(u32, maxStock, 3, "최대 재고");
    MEALKIT_FIELD(u32, stock, 3, "재고");
    MEALKIT_FIELD(u32, respawn, 0, "하나가 다시 생기는 시간 (틱)");
    MEALKIT_ARRAY(u32, kMaxStock, refillAt, "빠진 재고가 돌아오는 틱 (0이면 없음)");
};

// A herb on the floor (dropped by a survivor who was grabbed). Only survivors who need it pick it up; it goes back to its source later
MEALKIT_STRUCT(DroppedHerb) {
    MEALKIT_FIELD(Vec3, position, {}, "위치 (바닥)");
    MEALKIT_FIELD(u32, herb, 0, "약초 (herbs.table 행 번호)");
    MEALKIT_FIELD(u32, source, kNoSlot, "돌아갈 수급처 (herbSpots 칸)");
    MEALKIT_FIELD(TickTimer, expires, {}, "수급처로 돌아가는 때");
};

// A cauldron from the scene (Cauldron object): one user at a time, locked for a while after a kick
MEALKIT_STRUCT(CauldronSpot) {
    MEALKIT_FIELD(Vec3, position, {}, "위치");
    MEALKIT_FIELD(u32, user, kNoSlot, "젓는 사람");
    MEALKIT_FIELD(TickTimer, lockout, {}, "걷어차여서 못 쓰는 동안");
    MEALKIT_FIELD(TickTimer, revealed, {}, "끓어넘침: 술래에게 보이는 동안");
    MEALKIT_FIELD(u32, failedAt, 0, "마지막 타이밍 실패 폭발 틱 + 1 (맵 전체에 들림; 봇이 기억)");
};

// A character in the world: a floating capsule, a limp active ragdoll while downed or knocked over, or no body (ghost) while a script moves it
// (sim/Players.cpp).
MEALKIT_STRUCT(Pawn) {
    MEALKIT_FIELD(u32, player, 0, "플레이어 슬롯");
    MEALKIT_FIELD(Vec3, position, {}, "위치");
    MEALKIT_FIELD(Vec3, velocity, {}, "속도");
    MEALKIT_FIELD(mealkit::sim::Mover, mover, {}, "이동 (모드, 물리 바디, 땅에 닿음)");
    MEALKIT_FIELD(f32, fallSpeed, 0.0f, "공중에서 가장 빠른 낙하 속도 (m/s, 착지 이벤트)");
    MEALKIT_FIELD(bool, ghost, false, "물리 바디 없음 (넘기, 장벽 통과, 캐비닛: 스크립트가 옮김)");
    MEALKIT_FIELD(bool, limp, false, "래그돌 (기절하거나 밀리고 맞아서 넘어짐)");
};

// A seat in the match: a person or a bot. Persists through the match (a person who leaves is replaced by a bot).
// A physics body of this character (its capsule, or any part of its ragdoll): rays that only characters block skip them
inline bool pawnOwnsBody(const Pawn& p, mealkit::physics::BodyId body) {
    if (p.ghost || body == mealkit::physics::kInvalidBody) return false;
    if (p.mover.body == body) return true;
    if (p.mover.mode == mealkit::sim::MoveMode::Ragdoll)
        for (u32 i = 0; i < mealkit::sim::kRagdollParts; ++i)
            if (p.mover.ragdoll.parts[i] == body) return true;
    return false;
}

MEALKIT_STRUCT(PlayerSlot) {
    MEALKIT_FIELD(bool, connected, false, "참가");
    MEALKIT_FIELD(bool, bot, false, "봇");
    MEALKIT_FIELD(Id<Pawn>, pawn, {}, "캐릭터 (없으면 리스폰 대기)");
    MEALKIT_FIELD(TickTimer, respawn, {}, "리스폰");
    // Loadout (copied at match start, sim/Loadout.h)
    MEALKIT_FIELD(u32, setId, 0, "캐릭터 세트 (tables/sets.table 행 번호)");
    MEALKIT_FIELD(bool, plain, false, "퍽·고유 능력 없음 (테스트 좌석)");
    MEALKIT_FIELD(u32, taggerPerk, 0, "술래 퍽");
    MEALKIT_FIELD(u32, mobilityPerk, 0, "기동력 퍽");
    MEALKIT_FIELD(u32, wildcardPerk, 0, "변수 퍽");
    // Role and state (MEALKIT_ROUND_FIELD: back to its default in resetRound)
    MEALKIT_ROUND_FIELD(Role, role, Role::Survivor, "역할");
    MEALKIT_ROUND_FIELD(Health, health, Health::Healthy, "상태 (생존자)");
    MEALKIT_ROUND_FIELD(u32, recover, 0, "회복까지 남은 틱 (치료 중엔 배수로 줄어듦)");
    MEALKIT_ROUND_FIELD(Vec3, aim, (Vec3{0.0f, 0.0f, 1.0f}), "바라보는 방향 (수평, 길이 1)");
    MEALKIT_ROUND_FIELD(bool, walking, false, "걷기 (발자국·소리 없음)");
    MEALKIT_ROUND_FIELD(bool, crouching, false, "앉기");
    MEALKIT_ROUND_FIELD(TickTimer, hold, {}, "묶임 (새 술래, 시작 술래, 조형물 고르기)");
    MEALKIT_ROUND_FIELD(TickTimer, stunned, {}, "마법 장벽에 기절 (술래: 못 움직이고 공격·상호작용 못 함)");
    MEALKIT_ROUND_FIELD(TickTimer, knocked, {}, "넘어짐: 밀리거나 맞아서 래그돌로 날아간 동안 (못 움직이고 상호작용 못 함)");
    MEALKIT_ROUND_FIELD(u32, cabinet, kNoSlot, "숨어 있는 캐비닛 (cabinets 칸)");
    MEALKIT_ROUND_FIELD(Vec3, moveFrom, {}, "스크립트 이동 시작 (넘기, 장벽 통과)");
    MEALKIT_ROUND_FIELD(Vec3, moveTo, {}, "스크립트 이동 끝");
    MEALKIT_ROUND_FIELD(u32, moveTicks, 0, "스크립트 이동 시간 (틱)");
    // Information and perks (sim/Info.cpp, sim/Perks.cpp)
    MEALKIT_ROUND_FIELD(bool, running, false, "달리는 중 (생존자: 걷기·앉기 아니고 움직임)");
    MEALKIT_ROUND_FIELD(u32, runTicks, 0, "계속 달린 틱 수 (빠른 넘기의 도움닫기)");
    MEALKIT_ROUND_FIELD(u32, nextFootprint, 0, "다음 발자국을 남기는 틱");
    MEALKIT_ROUND_FIELD(u32, exhaust, 0, "남은 탈진 (틱, 달리는 동안 안 줄어듦)");
    MEALKIT_ROUND_FIELD(TickTimer, perkBoost, {}, "퍽 가속 (질주, 낙법, 도약)");
    MEALKIT_ROUND_FIELD(f32, perkBoostMul, 1.0f, "퍽 가속 배율");
    MEALKIT_ROUND_FIELD(bool, leapPending, false, "도약: 착지하면 가속");
    MEALKIT_ROUND_FIELD(bool, quickLatch, false, "캐비닛을 들어가거나 나온 뒤 스페이스를 뗄 때까지 새 동작을 시작하지 않음 (탭 한 번에 한 동작)");
    MEALKIT_ROUND_FIELD(u32, crouchTicks, 0, "그림자 걸음: 앉아 있은 틱");
    MEALKIT_ROUND_FIELD(TickTimer, shadow, {}, "그림자 걸음: 앉아서 달리는 동안");
    MEALKIT_ROUND_FIELD(TickTimer, deadHard, {}, "데드하드: 공격을 버티는 동안");
    MEALKIT_ROUND_FIELD(bool, deadHardUsed, false, "데드하드: 이번 부상에 썼음 (건강해지면 다시 쓸 수 있음)");
    MEALKIT_ROUND_FIELD(TickTimer, rooted, {}, "덩굴 속박: 못 움직이는 동안");
    MEALKIT_ROUND_FIELD(TickTimer, exposed, {}, "울림: 걸어도 발자국이 남는 동안");
    MEALKIT_ROUND_FIELD(TickTimer, premonition, {}, "예감: 다시 알려 주기까지");
    MEALKIT_ROUND_FIELD(bool, unbreakableUsed, false, "질긴 목숨을 이번 라운드에 썼음");
    MEALKIT_ROUND_FIELD(u32, chaseTicks, 0, "술래: 누군가를 보며 쫓은 틱 수 (추격자)");
    MEALKIT_ROUND_FIELD(u32, bloodlustTicks, 0, "술래: 피의 갈망 - 적중 없이 계속 쫓은 틱 수 (놓치거나 맞히면 0)");
    MEALKIT_ROUND_FIELD(u32, bloodlust, 0, "술래: 피의 갈망 단계 (0이면 없음, 단계마다 빨라짐)");
    MEALKIT_ROUND_FIELD(u32, chasedBy, kNoSlot, "생존자: 지금 쫓고 있는 술래 (보이는 거리 안, 없으면 kNoSlot)");
    MEALKIT_ROUND_FIELD(TickTimer, immune, {}, "되잡기 면역");
    MEALKIT_ROUND_FIELD(u32, immuneFrom, kNoSlot, "면역 대상 (교체한 새 술래)");
    MEALKIT_ROUND_FIELD(TickTimer, boost, {}, "교체 직후 빨라짐");
    MEALKIT_ROUND_FIELD(TickTimer, hitBoost, {}, "맞은 직후 빨라짐");
    // Tagger
    MEALKIT_ROUND_FIELD(u32, lunge, 0, "공격 중인 틱 (0이면 공격 안 함)");
    MEALKIT_ROUND_FIELD(TickTimer, attackCooldown, {}, "공격 후딜 (느려짐, 공격 못 함)");
    MEALKIT_ROUND_FIELD(TickTimer, pushCooldown, {}, "밀기 쿨타임 (연타로 남을 계속 못 밀게)");
    MEALKIT_ROUND_FIELD(bool, pushHeld, false, "지난 틱에 주 버튼이 눌려 있었음 (눌린 순간에만 밀기)");
    MEALKIT_ROUND_FIELD(TickTimer, abilityReady, {}, "고유 능력 쿨타임");
    // Hold interaction
    MEALKIT_ROUND_FIELD(Action, action, Action::None, "하는 중인 상호작용");
    MEALKIT_ROUND_FIELD(u32, actionTarget, kNoSlot, "상호작용 대상 슬롯");
    MEALKIT_ROUND_FIELD(u32, actionTicks, 0, "상호작용을 이어 온 틱");
    // Herbs and the cauldron (survivors; a role swap clears them)
    MEALKIT_ROUND_FIELD(u8, herbs, 0, "가진 약초 (비트: herbs.table 행 번호)");
    MEALKIT_ROUND_FIELD(u32, stir, 0, "가마솥 개인 진행 (틱, stirTime이면 탈출)");
    MEALKIT_ROUND_FIELD(TickTimer, stirPause, {}, "타이밍 실패로 진행이 멈춘 동안");
    MEALKIT_ROUND_FIELD(TickTimer, skillNext, {}, "다음 타이밍 입력이 시작되는 때 (젓는 동안)");
    MEALKIT_ROUND_FIELD(u32, skillStart, 0, "반대로 돌리기 체크: 방향이 바뀐 틱 + 1 (0이면 없음, 그 전은 예고)");
    MEALKIT_ROUND_FIELD(i32, stirDir, 1, "저어야 하는 방향 (1 = 시계 방향, -1 = 반대)");
    MEALKIT_ROUND_FIELD(f32, stirRate, 0.0f, "젓는 빠르기 (틱당 도, 부드럽게 한 값, + = 시계 방향)");
    MEALKIT_ROUND_FIELD(i32, botStir, 0, "봇이 이번 틱 돌린 양 (GameInput::stirTurn과 같은 단위)");
    // Statue (escaped)
    MEALKIT_ROUND_FIELD(u32, statueLook, kNoSlot, "고른 조형물 (statues.table 행 번호, 고르는 중이면 없음)");
    MEALKIT_ARRAY(u32, kStatueChoices, statueChoices, "제시된 조형물 (statues.table 행 번호)");
    MEALKIT_ROUND_FIELD(TickTimer, statueDeadline, {}, "조형물 고르기 마감 (지나면 첫 번째)");
    // Results
    MEALKIT_ROUND_FIELD(u32, escapeOrder, 0, "탈출 순서 (1부터, 0이면 탈출 못 함)");
    MEALKIT_ROUND_FIELD(u32, escapeTick, 0, "탈출한 틱");
    MEALKIT_FIELD(u32, score, 0, "결과 점수 (탈출 순서로)");
    MEALKIT_FIELD(u32, hits, 0, "이번 매치 공격 적중");
    MEALKIT_FIELD(u32, downs, 0, "이번 매치 기절시킨 수");
    MEALKIT_FIELD(u32, swaps, 0, "이번 매치 교체한 수 (술래로서)");
    MEALKIT_FIELD(u32, gathered, 0, "이번 매치 채집한 약초");
    MEALKIT_FIELD(u32, vaults, 0, "이번 매치 창틀 넘은 수");
    // Bot brain (bots and players with kButtonAuto)
    MEALKIT_ROUND_FIELD(u8, botButtons, 0, "봇이 누르는 버튼");
    MEALKIT_ROUND_FIELD(TickTimer, botThink, {}, "봇 다음 판단");
    MEALKIT_ROUND_FIELD(bool, botRepath, false, "봇 길찾기 대기");
    MEALKIT_FIELD(Vec3, botGoal, {}, "봇 목표 지점");
    MEALKIT_ROUND_FIELD(BotTask, botTask, BotTask::Wander, "봇이 하는 일");
    MEALKIT_ROUND_FIELD(u32, botSince, 0, "봇이 캐비닛에 숨은 틱 + 1 (0이면 안 숨음)");
    MEALKIT_ROUND_FIELD(u32, botSkillFor, 0, "봇이 판단한 바늘 (skillStart; 같으면 이미 정함)");
    MEALKIT_ROUND_FIELD(bool, botSkillMiss, false, "봇이 이번 바늘을 틀림 (일찍 누름)");
    MEALKIT_ROUND_FIELD(u32, botTarget, kNoSlot, "봇의 대상 (일에 따라 슬롯, 수급처, 가마솥, 떨어진 약초)");
    MEALKIT_ARRAY(Vec3, kBotPathPoints, botPath, "봇 경로 지점");
    MEALKIT_ROUND_FIELD(u32, botPathCount, 0, "봇 경로 지점 수");
    MEALKIT_ROUND_FIELD(u32, botPathNext, 0, "봇 다음 경로 지점");
};

// Simulation → view notifications (sound/effects). sim/ only writes them. The feedback table (assets/game.feedback) chooses feedback by kind name.
// These are the contract the game feel work builds on (docs/ROADMAP.md M7): add kinds rather than reading state differences in view/.
//   Attack: a swing starts (player = tagger). Miss: it ended without a hit. Hit: player = tagger, other = survivor, value = new Health.
//   Downed: player = survivor, other = tagger. Recovered: value = new Health. Heal*/Grab*: player = actor, other = target.
//   Swap: player = old tagger (now survivor), other = new tagger. NewTagger: a starting tagger.
//   Herb events: value = herb row. CauldronFail: heard map-wide (position = the cauldron). Kicked: player = kicker, other = stirrer.
//   SkillCheck: a reverse check is announced (the direction flips skillWarn later). SkillGreat: the press hit the front of the zone. Escaped: value = escape order. StatueChosen: value = statues row.
//   Push: player = who pushed, other = the survivor pushed (kNoPlayer for a decoration statue), position = where they were.
//   PerkUsed: value = PerkEffect. Ability: value = AbilityKind (Blink: position = where it landed). VineHit: other = the rooted.
//   Knocked: player = the survivor thrown as a ragdoll, value = the push speed (m/s). Bloodlust: player = tagger, value = new tier (0 = lost).
//   DeadHardStart: player = survivor (the dodge motion starts).
//   Vault: value = 2 fast (loud noise), 1 medium, 0 slow. LoudNoise: position = where. CabinetOpen: value = 1 when someone was inside (swap). Barrier*: position = barrier.
MEALKIT_ENUM(EventKind, u8, Spawn, Land, Fall, Countdown, MatchStart, MatchEnd, Impact, HoldEnd, NewTagger, Attack, Miss, Hit,
             Downed, Recovered, HealStart, HealEnd, GrabStart, GrabCancel, Swap, EndgameStart, GatherStart, GatherStop,
             HerbGathered, StockBack, HerbDropped, HerbPickup, HerbReturned, StirStart, StirStop, SkillCheck, SkillHit,
             CauldronFail, KickStart, KickStop, Kicked, Escaped, StatueChosen, Vault, VaultEnd, CabinetEnter, CabinetHide,
             CabinetLeave, CabinetOpenStart, CabinetOpen, BarrierRaise, BarrierStun, BarrierPass, BarrierBreakStart, BarrierBreak,
             StunEnd, PerkUsed, Exhausted, ExhaustEnd, DeadHardBlock, WindowSealed, CauldronRevealed, Ability, FirewallEnd, VineHit,
             Blink, SkillGreat, Push, LoudNoise, WindowBlocked, Knocked, Bloodlust, DeadHardStart);
inline constexpr u8 kNoPlayer = 0xFF;

MEALKIT_STRUCT(GameEvent) {
    MEALKIT_FIELD(EventKind, kind, EventKind::Spawn, "종류");
    MEALKIT_FIELD(u8, player, kNoPlayer, "플레이어 슬롯");
    MEALKIT_FIELD(u8, other, kNoPlayer, "상대 슬롯");
    MEALKIT_FIELD(Vec3, position, {}, "위치");
    MEALKIT_FIELD(f32, value, 0.0f, "카운트다운: 남은 초, 착지: 낙하 속도, 맞음·회복: 새 상태, 부딪힘: 속도");
};

inline GameEvent makeEvent(EventKind kind, u8 player, Vec3 position, f32 value, u8 other = kNoPlayer) {
    GameEvent e;
    e.kind = kind;
    e.player = player;
    e.other = other;
    e.position = position;
    e.value = value;
    return e;
}
inline constexpr u32 kMaxEventsPerTick = 64;

// Match phase (matchflow/sim/MatchFlow.h, driven by sim/Match.cpp). The screen flow opens the results screen at Results
using MatchPhase = matchflow::FlowPhase;

// A decoration statue of the scene (StatueSpot object): the same capsule, mass and friction as an escaped survivor's statue body, so pushing it
// feels like pushing a real one (the disguise: nothing tells them apart). Only slides; never tips over
MEALKIT_STRUCT(DecorStatue) {
    MEALKIT_FIELD(u32, look, 0, "모양 (statues.table 행 번호)");
    MEALKIT_FIELD(Vec3, position, {}, "위치 (캡슐 중심)");
    MEALKIT_FIELD(Vec3, velocity, {}, "속도");
    MEALKIT_FIELD(mealkit::sim::Mover, mover, {}, "이동 (캡슐 물리 바디)");
};

MEALKIT_STRUCT(WorldState) {
    MEALKIT_FIELD(u32, tick, 0, "틱");
    MEALKIT_FIELD(matchflow::MatchFlow, flow, {}, "매치 흐름 (단계, 라운드)");
    MEALKIT_FIELD(u32, playerCount, 0, "참가자 수 (사람 + 봇)");
    MEALKIT_FIELD(u32, humanCount, 0, "입력을 보내는 사람 수 (앞쪽 슬롯)");
    MEALKIT_ARRAY(PlayerSlot, mealkit::session::kMaxPlayers, slots, "플레이어 슬롯");
    MEALKIT_FIELD(mealkit::sim::Pool<Pawn>, pawns, {}, "캐릭터");
    MEALKIT_FIELD(u32, roundStart, 0, "판 시작 틱");
    MEALKIT_FIELD(u32, matchEnd, 0, "판이 끝나는 틱 (막판 단축으로 당겨짐)");
    MEALKIT_FIELD(bool, endgame, false, "막판 단축됨");
    MEALKIT_FIELD(u32, escapedCount, 0, "탈출한 수");
    MEALKIT_FIELD(u32, hits, 0, "이번 매치 공격 적중 수");
    MEALKIT_FIELD(u32, downs, 0, "이번 매치 기절 수");
    MEALKIT_FIELD(u32, swaps, 0, "이번 매치 역할 교체 수");
    MEALKIT_FIELD(u32, heals, 0, "이번 매치 치료 시작 수");
    MEALKIT_FIELD(u32, kicks, 0, "이번 매치 걷어차기 수");
    MEALKIT_FIELD(u32, skillFails, 0, "이번 매치 타이밍 실패 수");
    MEALKIT_ARRAY(HerbSpot, kMaxSources, herbSpots, "약초 수급처 (씬 순서)");
    MEALKIT_FIELD(u32, herbSpotCount, 0, "약초 수급처 수");
    MEALKIT_ARRAY(DecorStatue, kMaxDecor, decor, "움직이는 장식 석상 (씬 순서)");
    MEALKIT_FIELD(u32, decorCount, 0, "장식 석상 수");
    MEALKIT_ARRAY(CauldronSpot, kMaxCauldrons, cauldrons, "가마솥 (씬 순서)");
    MEALKIT_FIELD(u32, cauldronCount, 0, "가마솥 수");
    MEALKIT_FIELD(mealkit::sim::Pool<DroppedHerb>, dropped, {}, "떨어진 약초");
    MEALKIT_ARRAY(WindowSpot, kMaxWindows, windows, "창틀 (씬 순서)");
    MEALKIT_FIELD(u32, windowCount, 0, "창틀 수");
    MEALKIT_ARRAY(NoiseSpot, kMaxNoises, noises, "큰 소리 알림 (돌아가며 덮어씀)");
    MEALKIT_FIELD(u32, nextNoise, 0, "다음에 쓸 큰 소리 알림 칸");
    MEALKIT_ARRAY(CabinetSpot, kMaxCabinets, cabinets, "캐비닛 (씬 순서)");
    MEALKIT_FIELD(u32, cabinetCount, 0, "캐비닛 수");
    MEALKIT_ARRAY(BarrierSpot, kMaxBarriers, barriers, "마법 장벽 (씬 순서)");
    MEALKIT_FIELD(u32, barrierCount, 0, "마법 장벽 수");
    MEALKIT_FIELD(u32, vaults, 0, "이번 매치 창틀 넘은 수");
    MEALKIT_FIELD(u32, catches, 0, "이번 매치 캐비닛 적발 수");
    MEALKIT_FIELD(u32, stuns, 0, "이번 매치 장벽 기절 수");
    MEALKIT_FIELD(mealkit::sim::Pool<Footprint>, footprints, {}, "발자국");
    MEALKIT_FIELD(mealkit::sim::Pool<FireWall>, firewalls, {}, "화염벽");
    MEALKIT_FIELD(mealkit::sim::Pool<FrostZone>, frostZones, {}, "서리 장판");
    MEALKIT_FIELD(mealkit::sim::Pool<Vine>, vines, {}, "날아가는 덩굴");
    MEALKIT_FIELD(mealkit::sim::Pool<Decoy>, decoys, {}, "분신 (가짜 술래)");
    MEALKIT_ARRAY(u32, kPerkEffects, perkUses, "퍽이 발동한 수 (PerkEffect 순서)");
    MEALKIT_ARRAY(u32, kAbilityKinds, abilityUses, "고유 능력을 쓴 수 (AbilityKind 순서)");
    MEALKIT_FIELD(u32, vineHits, 0, "덩굴에 속박된 수");
    MEALKIT_FIELD(mealkit::Pcg32, rng, {}, "난수 (시작 술래, 봇)");
    MEALKIT_FIELD(mealkit::systems::ComponentStore, parts, {}, "조합한 부품 (game.compose)");
};

// Definition tables read at match start (app/Headless.cpp startWorld; content hash)
struct GameTables {
    mealkit::sim::Table<CharacterSet> sets;  // tables/sets.table (herb refs resolved)
    mealkit::sim::Table<PerkKind> perks;     // tables/perks.table
    mealkit::sim::Table<HerbKind> herbs;     // tables/herbs.table
    mealkit::sim::Table<StatueLook> statues; // tables/statues.table
    mealkit::sim::Table<FlowRow> flow;       // tables/flow.table
};

// The whole simulation. sim/ system functions (Systems.h) take only this (World&).
struct World {
    World() = default;
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // humans = people in the match (input senders); bots fill up to tuning.botFill. loadouts[p] = player p's choice (missing: first set).
    // physicsThreads = 0 matches the core count
    void reset(u64 seed, u32 humans, const Tuning& tuning, const GameTables& tables, const std::vector<Loadout>& loadouts,
               const mealkit::systems::Composition& composition, const mealkit::scene::Scene& scene, mealkit::asset::ModelCache& models,
               u32 tickRate, u32 physicsThreads = 0);
    // Changes tuning mid-match (editor solo play only)
    void setTuning(const Tuning& value);
    void step(const mealkit::session::TickInputs& inputs);
    u64 hash() const;
    u32 activeBodies() const { return physics.activeBodyCount(); }

    // Data decided at match start
    u32 tickRate = 30;
    f32 tickDt = 1.0f / 30.0f; // const-ok: default (reset sets it from the project tick rate)
    std::vector<Vec3> spawns;  // the scene's spawn points
    Vec3 arenaMin, arenaMax;   // MatchArea
    Tuning tuning;
    matchflow::MatchRules rules;           // from tuning (sim/Match.cpp matchRules)
    GameTables tables;                      // definition tables (content hash)
    mealkit::systems::Runner systems; // runs game.compose and flow.table on state.parts (not state: same on every peer)
    u32 zoneCount = 0;                // RuleZone objects in scene order: state.parts slots of kind RuleZone
    struct TestSeat {                  // TestLoadout objects of the scene (not state: same on every peer)
        u32 slot = kNoSlot;
        StartRole start = StartRole::Random;
        u32 set = kNoSlot, taggerPerk = kNoSlot, mobilityPerk = kNoSlot, wildcardPerk = kNoSlot;
        bool plain = false;
    };
    std::vector<TestSeat> testSeats;
    mealkit::sim::NavGrid nav;         // baked from the static scene at reset, same on every peer (not state)
    mealkit::sim::NavSearch navSearch; // A* scratch memory (not state)

    // State
    WorldState state;
    GameInput inputs[mealkit::session::kMaxPlayers] = {}; // this tick's inputs (filled at the start of step, zero for bot seats)
    mealkit::physics::PhysicsWorld physics;

    // This tick's view notifications (cleared at the start of step, not hashed)
    mealkit::sim::TickEvents<GameEvent, kMaxEventsPerTick> events;
};

// Lookups also used by the view side (read only)
const Pawn* playerPawn(const WorldState& state, u32 slot); // nullptr while waiting to respawn
bool aliveInRound(const PlayerSlot& slot);                 // connected and not escaped
bool isTagger(const PlayerSlot& slot);
bool isSurvivor(const PlayerSlot& slot);                   // connected survivor (any health)
bool botDriven(const World& world, u32 slot);              // a bot seat, or a player whose input asks for the bot AI
u8 heldButtons(const World& world, u32 slot);              // this tick's buttons (the bot's own for bot-driven slots)
u32 survivorsLeft(const WorldState& state);                // connected survivors who haven't escaped
f32 recoverFraction(const World& world, u32 slot);         // 0..1 of the current recovery done (0 when healthy)
f32 actionFraction(const World& world, u32 slot);          // 0..1 of a hold in progress (heal: the target's recovery, stir: my progress)
u8 neededHerbs(const World& world, u32 slot);              // bits of the herbs the slot's survivor form needs
bool hasAllHerbs(const World& world, u32 slot);
u32 skillZoneTicks(const World& world, u32 slot); // how long a reverse check gives this stirrer to turn the other way (Steady Hands)
i32 stirInput(const World& world, u32 slot);     // this tick's stir turn (GameInput::stirTurn, or the bot's own)
bool stirTooFast(const World& world, u32 slot);  // circling faster than stirMaxRate (no progress)
bool stirTooSlow(const World& world, u32 slot);  // not circling the right way fast enough (no progress)
bool frozen(const WorldState& state, u32 slot);           // held (new tagger, statue choice) or stunned by a barrier
bool hidden(const PlayerSlot& slot);                       // inside a cabinet (nobody can see, hit, heal or grab them)
bool scripted(const PlayerSlot& slot);                     // vaulting or passing a barrier: the body follows a script
bool hasPerk(const World& world, u32 slot, PerkEffect effect); // the slot's perk of that kind is this one and works in its role
const PerkKind* perkOf(const World& world, u32 slot, PerkEffect effect); // that perk's row (nullptr if the slot doesn't have it working)
bool anyTaggerHas(const World& world, PerkEffect effect);  // some tagger has this tagger perk
f32 nearestTaggerDistance(const WorldState& state, u32 slot); // flat distance to the nearest tagger (a big number if none)
bool lineOfSight(const World& world, const Pawn& from, const Vec3& to); // nothing but characters between a pawn and a point (the HUD minimap and name tags)
bool inTerrorRadius(const World& world, u32 slot);         // a survivor within terrorRadius of a tagger (heartbeat)
f32 terrorFraction(const World& world, u32 slot);          // distance to the nearest tagger or decoy over its terror radius (Soft Step: smaller); < 1 inside
bool footprintVisibleTo(const World& world, const Footprint& f, u32 tagger); // Hunter's Eye stretches the life for that tagger

} // namespace fusetag
