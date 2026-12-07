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
    MEALKIT_VIEW_FIELD(mealkit::Color, color, {}, "색 (화면만)");
};
MEALKIT_TABLE(StatueLook, "tables/statues.table", 0);

// Tagger ability of a character set (M4)
MEALKIT_ENUM(AbilityKind, mealkit::u8, Firewall, FrostField, Blink, VineSnare);

// Character sets: a tagger form + a survivor form. The row id names the set: string keys "set.<id>", "set.<id>.tagger",
// "set.<id>.survivor" on the view side. The survivor form needs its three herbs to stir a cauldron
MEALKIT_STRUCT(CharacterSet) {
    MEALKIT_FIELD(AbilityKind, ability, AbilityKind::Firewall, "술래 고유 능력");
    MEALKIT_FIELD(mealkit::Ticks, abilityCooldown, mealkit::Ticks::seconds(30.0f), "고유 능력 쿨타임 (초)");
    MEALKIT_FIELD(mealkit::RowRef<HerbKind>, herb1, {}, "생존자 폼이 필요한 약초 1");
    MEALKIT_FIELD(mealkit::RowRef<HerbKind>, herb2, {}, "약초 2");
    MEALKIT_FIELD(mealkit::RowRef<HerbKind>, herb3, {}, "약초 3");
};
MEALKIT_TABLE(CharacterSet, "tables/sets.table", 0);

// Flow rows (engine docs/MODULES.md "Composition"): what an event does, e.g. entering the mud slows a player (sim/Rules.cpp).
// RuleZone and RuleTimer scene objects are named by their `rule`, which the rows' `from` picks.
using mealkit::systems::FlowRow;
MEALKIT_TABLE(FlowRow, "tables/flow.table", 0);

} // namespace fusetag
