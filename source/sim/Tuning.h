#pragma once

#include "mealkit/core/Reflect.h"
#include "mealkit/sim/Movement.h"
#include "mealkit/sim/NavGrid.h"
#include "sim/tuning/MatchTuning.h"
#include "sim/tuning/HealthTuning.h"
#include "sim/tuning/SwapTuning.h"
#include "sim/tuning/AttackTuning.h"
#include "sim/tuning/KnockTuning.h"
#include "sim/tuning/BloodlustTuning.h"
#include "sim/tuning/CauldronTuning.h"
#include "sim/tuning/WindowTuning.h"
#include "sim/tuning/InfoTuning.h"
#include "sim/tuning/PerkTuning.h"
#include "sim/tuning/BarrierTuning.h"
#include "sim/tuning/ExitTuning.h"
#include "sim/tuning/EscapeTuning.h"
#include "sim/tuning/PushTuning.h"
#include "sim/tuning/SpeedTuning.h"
#include "sim/tuning/PawnTuning.h"
#include "sim/tuning/BotTuning.h"
#include "sim/tuning/SceneTuning.h"

// Game tuning values: assets/game.tuning (edited in the editor [Tuning] panel). The World copies it at match start.
// In multiplayer it's fixed at match start and goes into the content hash (peers using different values are rejected).
// One struct per system in sim/tuning/<Name>Tuning.h (keys <group>.<field>, e.g. cauldron.brewTime); `move` and `nav` are the engine's.
// World.h only forward-declares Tuning: sim/ code reads a group with tuningOf<XTuning>(world) after including that group's header, so only
// the files that read a group recompile when it changes. Only this header, Tuning.cpp and the app files include the whole struct.
// Values that differ per map go in scene objects (sim/Objects.h), display-only values in view/ViewTuning.h (engine docs/CODING_MODEL.md "Where to put numbers").
// Keys follow docs/DESIGN.md "Tuning keys" (rules v3: docs/RULES_V3.md).
namespace fusetag {

MEALKIT_STRUCT(Tuning) {
    MEALKIT_FIELD(mealkit::sim::MoveTuning, move, {}, "이동");
    MEALKIT_FIELD(mealkit::sim::NavBakeSettings, nav, {}, "길찾기 그리드");
    MEALKIT_FIELD(MatchTuning, match, {}, "경기 흐름");
    MEALKIT_FIELD(HealthTuning, health, {}, "생존자 상태");
    MEALKIT_FIELD(SwapTuning, swap, {}, "역할 교체");
    MEALKIT_FIELD(AttackTuning, attack, {}, "술래 공격");
    MEALKIT_FIELD(KnockTuning, knock, {}, "넘어짐");
    MEALKIT_FIELD(BloodlustTuning, bloodlust, {}, "피의 갈망");
    MEALKIT_FIELD(CauldronTuning, cauldron, {}, "가마솥");
    MEALKIT_FIELD(WindowTuning, window, {}, "창틀");
    MEALKIT_FIELD(InfoTuning, info, {}, "정보 (발자국·공포·소리)");
    MEALKIT_FIELD(PerkTuning, perk, {}, "퍽·낙하");
    MEALKIT_FIELD(BarrierTuning, barrier, {}, "마법 장벽");
    MEALKIT_FIELD(ExitTuning, exit, {}, "출구");
    MEALKIT_FIELD(EscapeTuning, escape, {}, "탈출·조형물");
    MEALKIT_FIELD(PushTuning, push, {}, "밀기");
    MEALKIT_FIELD(SpeedTuning, speed, {}, "이동 속도");
    MEALKIT_FIELD(PawnTuning, pawn, {}, "캐릭터 몸");
    MEALKIT_FIELD(BotTuning, bot, {}, "봇·길찾기");
    MEALKIT_FIELD(SceneTuning, scene, {}, "씬");
};

} // namespace fusetag
