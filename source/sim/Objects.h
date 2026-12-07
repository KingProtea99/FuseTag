#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/Tables.h"

// Scene object kinds declared by the game. Shown in the editor [Add] menu and inspector, and field values are saved in the scene file.
// The World reads them with scene::readObject<T>(entity) when a match starts (sim/World.cpp loadScene).
// Values that differ per map (ranges, counts, heights) go into the position/size/fields of these objects instead of code constants.
namespace fusetag {

// Play area (one per scene): the box the bots' nav grid is baked in and where they pick places to run to
MEALKIT_OBJECT(MatchArea) {
    static constexpr const char* kObjectLabel = "Match area";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
};

// Rule zone (area): reports who enters and leaves; tables/flow.table rows with from = rule say what happens (sim/Rules.cpp)
MEALKIT_OBJECT(RuleZone) {
    static constexpr const char* kObjectLabel = "Rule zone";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
    MEALKIT_FIELD(std::string, rule, "", "Rule|a name the flow.table rows use in 'from'|pick=list:flow.from");
};

// Rule timer: on for onTime at the start of every period from start; reports started and ended to the flow rows
MEALKIT_OBJECT(RuleTimer) {
    static constexpr const char* kObjectLabel = "Rule timer";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectMarker;
    MEALKIT_FIELD(mealkit::Ticks, period, mealkit::Ticks::seconds(30.0f), "Period (s, 0 = once)");
    MEALKIT_FIELD(mealkit::Ticks, onTime, mealkit::Ticks::seconds(5.0f), "On time (s)");
    MEALKIT_FIELD(mealkit::Ticks, start, mealkit::Ticks::seconds(20.0f), "First on (s from match start)");
    MEALKIT_FIELD(std::string, rule, "", "Rule|a name the flow.table rows use in 'from'|pick=list:flow.from");
};

} // namespace fusetag
