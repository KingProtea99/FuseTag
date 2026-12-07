#pragma once

#include "mealkit/core/Reflect.h"
#include "mealkit/sim/Table.h"
#include "mealkit/core/Composition.h"

// Definition data tables (docs/CODING_MODEL.md "Many items of the same shape"): assets/tables/*.table, editor [Tables] panel.
namespace fusetag {

// Tagger ability of a character set (M4)
MEALKIT_ENUM(AbilityKind, mealkit::u8, Firewall, FrostField, Blink, VineSnare);

// Character sets: a tagger form + a survivor form. The row id names the set: string keys "set.<id>", "set.<id>.tagger",
// "set.<id>.survivor" on the view side. Herbs come in M2 (tables/herbs.table)
MEALKIT_STRUCT(CharacterSet) {
    MEALKIT_FIELD(AbilityKind, ability, AbilityKind::Firewall, "술래 고유 능력");
    MEALKIT_FIELD(mealkit::Ticks, abilityCooldown, mealkit::Ticks::seconds(30.0f), "고유 능력 쿨타임 (초)");
};
MEALKIT_TABLE(CharacterSet, "tables/sets.table", 0);

// Flow rows (engine docs/MODULES.md "Composition"): what an event does, e.g. entering the mud slows a player (sim/Rules.cpp).
// RuleZone and RuleTimer scene objects are named by their `rule`, which the rows' `from` picks.
using mealkit::systems::FlowRow;
MEALKIT_TABLE(FlowRow, "tables/flow.table", 0);

} // namespace fusetag
