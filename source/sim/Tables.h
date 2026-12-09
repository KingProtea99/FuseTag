#pragma once

#include "mealkit/core/Reflect.h"
#include "mealkit/sim/Table.h"
#include "mealkit/core/Composition.h"

// Definition data tables (docs/CODING_MODEL.md "Many items of the same shape"): assets/tables/*.table, editor [Tables] panel.
namespace fusetag {

// Herbs (docs/DESIGN.md "Herbs and sources"). The row id names the herb: string key "herb.<id>" on the view side.
// HerbSource scene objects say where each one grows
MEALKIT_STRUCT(HerbKind) {
    MEALKIT_VIEW_FIELD(mealkit::Color, color, {}, "색 (화면만)");
};
MEALKIT_TABLE(HerbKind, "tables/herbs.table", 0);

// Statue looks an escaped survivor picks from (3 offered at random). Row id: string key "statue.<id>"
MEALKIT_STRUCT(StatueLook) {
    MEALKIT_VIEW_FIELD(mealkit::Vec3, size, (mealkit::Vec3{0.8f, 1.8f, 0.8f}), "크기 (m, 화면만; 모델이 생기면 모델 크기)");
    MEALKIT_VIEW_FIELD(mealkit::Color, color, {}, "색 (모델이 없을 때만, 화면만)");
    MEALKIT_VIEW_FIELD(std::string, model, "", "모델 (화면만, 장식 석상과 같은 파일·크기여야 위장이 된다)");
};
MEALKIT_TABLE(StatueLook, "tables/statues.table", 0);

// Perks (docs/DESIGN.md "Perks"): each player picks one of each kind. Tagger perks work while a tagger, the others while a survivor.
// The row id names the perk: string key "perk.<id>". The numbers per effect (sim/Perks.cpp):
//   QuickHands: amount = cabinet opening time saved (0.5 = 50%)          SealingSill: time = sealed, time2 = cooldown per window
//   BoilOver: time = cauldron shown to taggers, time2 = fail pause         HuntersEye: amount = footprint life multiplier (taggers' view)
//   Dash: amount = speed ×, time = how long                               Breakfall: amount = speed ×, time, amount2 = fall height (m)
//   Leap: amount = speed ×, time, amount2 = vault time saved (0 = none, as DbD)  ShadowStep: time = crouched before, time2 = how long
//   Lightweight: amount = footprint life multiplier                       DeadHard: time = how long attacks are withstood, amount = speed × for time2
//   HerbSense: (view only)                                                SteadyHands: amount = reverse check time ×, amount2 = fail pause ×
// Second round (docs/IMPROVEMENTS_2026-12-09b.md 5.2):
//   Hush: crouching, my loud noises aren't made                           Premonition: amount = tagger range (m), amount2 = view cone (deg), time = cooldown
//   Camaraderie: amount = healing rate × (healing someone)                Unbreakable: amount = the first downed recovery time × (once a match)
//   QuietPouch: a failed herb mission makes no loud noise                 Trickster: raising a barrier → amount speed × for time (exhausts)
//   LastBreath: amount = action speed × while amount2 or fewer survivors remain   DarkAffinity: amount = footprint life × underground or under a roof
//   PredatorEar: amount = loud noise display time × (view)                SoftStep: amount = terror radius − (m)
//   Pursuer: chasing someone in sight for time → amount speed ×           OminousAura: survivors past amount of stirTime pulse on the map every time (view)
MEALKIT_ENUM(PerkSlot, mealkit::u8, Tagger, Mobility, Wildcard);
MEALKIT_ENUM(PerkEffect, mealkit::u8, QuickHands, SealingSill, BoilOver, HuntersEye, Dash, Breakfall, Leap, ShadowStep, Lightweight,
             DeadHard, HerbSense, SteadyHands, Hush, Premonition, Camaraderie, Unbreakable, QuietPouch, Trickster, LastBreath,
             DarkAffinity, PredatorEar, SoftStep, Pursuer, OminousAura);
inline constexpr mealkit::u32 kPerkEffects = 24;
MEALKIT_STRUCT(PerkKind) {
    MEALKIT_FIELD(PerkSlot, slot, PerkSlot::Tagger, "종류 (술래 / 기동력 / 변수)");
    MEALKIT_FIELD(PerkEffect, effect, PerkEffect::QuickHands, "효과");
    MEALKIT_FIELD(mealkit::f32, amount, 1.0f, "수치 1 (배율, 비율)");
    MEALKIT_FIELD(mealkit::f32, amount2, 0.0f, "수치 2");
    MEALKIT_FIELD(mealkit::Ticks, time, mealkit::Ticks::seconds(0.0f), "시간 1 (초)");
    MEALKIT_FIELD(mealkit::Ticks, time2, mealkit::Ticks::seconds(0.0f), "시간 2 (초)");
    MEALKIT_FIELD(bool, exhausts, false, "쓰면 탈진");
};
MEALKIT_TABLE(PerkKind, "tables/perks.table", 0);

// Tagger ability of a character set (sim/Abilities.cpp). Numbers in the set's row:
//   Firewall: range = distance ahead (m), size = wall width (m), time = how long it stands
//   FrostField: size = radius (m), time = how long, amount = survivors' slowdown (0.3 = 30% slower)
//   Blink: range = distance (m, stops before walls)
//   VineSnare: range = how far it flies (m), amount = speed (m/s), size = hit radius (m), time = root time
//   Gust:       range = reach ahead (m), amount = cone half angle (deg), size = push distance (m)
//   Decoy:      amount = speed (m/s), time = how long the fake tagger runs
//   Toll:       range = radius (m), time = how long survivors in it leave footprints even walking
//   SealNote:   range = reach (m), time = how long the window or barrier is sealed
MEALKIT_ENUM(AbilityKind, mealkit::u8, Firewall, FrostField, Blink, VineSnare, Gust, Decoy, Toll, SealNote);
inline constexpr mealkit::u32 kAbilityKinds = 8;

// Character sets: a tagger form + a survivor form. The row id names the set: string keys "set.<id>" (the one name), "set.<id>.monster"
// (the tagger form) and "ability.<id>.desc" on the view side. The survivor form needs its three herbs to stir a cauldron
MEALKIT_STRUCT(CharacterSet) {
    MEALKIT_FIELD(AbilityKind, ability, AbilityKind::Firewall, "술래 고유 능력");
    MEALKIT_FIELD(mealkit::Ticks, abilityCooldown, mealkit::Ticks::seconds(30.0f), "고유 능력 쿨타임 (초)");
    MEALKIT_FIELD(mealkit::f32, abilityRange, 0.0f, "능력 거리 (m)");
    MEALKIT_FIELD(mealkit::f32, abilitySize, 0.0f, "능력 크기 (m: 벽 폭, 장판 반지름, 투사체 판정)");
    MEALKIT_FIELD(mealkit::Ticks, abilityTime, mealkit::Ticks::seconds(0.0f), "능력 지속 (초: 벽, 장판, 속박)");
    MEALKIT_FIELD(mealkit::f32, abilityAmount, 0.0f, "능력 수치 (장판: 느려지는 비율, 투사체: 속도 m/s)");
    MEALKIT_FIELD(mealkit::RowRef<HerbKind>, herb1, {}, "생존자 폼이 필요한 약초 1");
    MEALKIT_FIELD(mealkit::RowRef<HerbKind>, herb2, {}, "약초 2");
    MEALKIT_FIELD(mealkit::RowRef<HerbKind>, herb3, {}, "약초 3");
    // Looks (view only, not in the hash): the body color is the set's, the silhouette the form's size; the player's color is a small sash
    MEALKIT_VIEW_FIELD(mealkit::Color, color, (mealkit::Color::rgb(200, 200, 200)), "세트 주색 (화면만: 두 폼의 몸 색)");
    MEALKIT_VIEW_FIELD(mealkit::Color, uiColor, (mealkit::Color::rgb(200, 200, 200)), "UI용 세트 색 (화면만: 어두운 바탕에서 읽히게 밝힌 값, docs/ART_DIRECTION.md 2)");
    MEALKIT_VIEW_FIELD(mealkit::Vec3, taggerScale, (mealkit::Vec3{1.15f, 1.15f, 1.15f}), "술래 폼 크기 배율 (화면만: 실루엣)");
    MEALKIT_VIEW_FIELD(std::string, survivorModel, "", "생존자 폼 모델 (화면만, 비우면 view.tuning의 pawnModel)");
    MEALKIT_VIEW_FIELD(std::string, taggerModel, "", "술래 폼 모델 (화면만, 비우면 view.tuning의 pawnModel)");
    MEALKIT_VIEW_FIELD(mealkit::Vec3, survivorScale, (mealkit::Vec3{1.0f, 1.0f, 1.0f}), "생존자 폼 크기 배율 (화면만)");
    MEALKIT_VIEW_FIELD(std::string, prop, "", "캡슐 캐릭터 머리 위 세트 소품 (화면만: models/characters/capsule/prop_*.glb)");
    MEALKIT_VIEW_FIELD(std::string, monster, "", "술래 괴물 모습 부품 앞부분 (화면만: <이것>_body/head/hand/foot.glb, art/blender/make_monsters.py)");
};
MEALKIT_TABLE(CharacterSet, "tables/sets.table", 0);

// Flow rows (engine docs/MODULES.md "Composition"): what an event does, e.g. entering the mud slows a player (sim/Rules.cpp).
// RuleZone and RuleTimer scene objects are named by their `rule`, which the rows' `from` picks.
using mealkit::systems::FlowRow;
MEALKIT_TABLE(FlowRow, "tables/flow.table", 0);

} // namespace fusetag
