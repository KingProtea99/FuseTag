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

// Herb source: survivors who need its herb hold interact next to it to gather one (sim/Herbs.cpp). Stock and refill time are per map
MEALKIT_OBJECT(HerbSource) {
    static constexpr const char* kObjectLabel = "Herb source";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectMarker;
    MEALKIT_FIELD(mealkit::RowRef<HerbKind>, herb, {}, "Herb (tables/herbs.table)");
    MEALKIT_FIELD(mealkit::u32, stock, 3, "Stock (at most 8)");
    MEALKIT_FIELD(mealkit::Ticks, respawn, mealkit::Ticks::seconds(45.0f), "One taken comes back after (s)");
};

// Cauldron: one survivor with all three herbs stirs here to escape (sim/Cauldrons.cpp). Its body is a separate solid scene object
MEALKIT_OBJECT(Cauldron) {
    static constexpr const char* kObjectLabel = "Cauldron";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectMarker;
};

// Vault window (area, axis-aligned): the box is the sill, a solid the game creates. Crossed only by vaulting (hold interact) across its
// thin side (sim/Windows.cpp)
MEALKIT_OBJECT(VaultWindow) {
    static constexpr const char* kObjectLabel = "Window";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
};

// Cabinet (area, axis-aligned): the box is the cabinet, a solid the game creates. One survivor hides inside (sim/Cabinets.cpp)
MEALKIT_ENUM(Facing, mealkit::u8, North, South, East, West);
MEALKIT_OBJECT(Cabinet) {
    static constexpr const char* kObjectLabel = "Cabinet";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
    MEALKIT_FIELD(Facing, door, Facing::North, "Door faces (North = +Z, East = +X)");
};

// Magic barrier (area, axis-aligned across a passage): a survivor raises it into a wall there; survivors pass through it, taggers
// break it once (sim/Barriers.cpp)
MEALKIT_OBJECT(Barrier) {
    static constexpr const char* kObjectLabel = "Magic barrier";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
};

// Decoration statue (marker, at its feet): a statue the scene shows that survivors can push around like a real escaped player's statue
// (sim/Push.cpp). The look row gives the model and size; escaped players choose among the same rows, so a decoration and a statue look alike
MEALKIT_OBJECT(StatueSpot) {
    static constexpr const char* kObjectLabel = "Statue";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectMarker;
    MEALKIT_FIELD(mealkit::RowRef<StatueLook>, look, {}, "Look (tables/statues.table)");
};

// Test loadout (marker): in this scene, seat `slot` (bot or person) plays with this set and these perks, and may be made to start as a tagger or a
// survivor. For test arenas (scenarios); empty fields keep the bot's random choice
MEALKIT_ENUM(StartRole, mealkit::u8, Random, Tagger, Survivor);
MEALKIT_OBJECT(TestLoadout) {
    static constexpr const char* kObjectLabel = "Test loadout";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectMarker;
    MEALKIT_FIELD(mealkit::u32, slot, 1, "Seat (player slot)");
    MEALKIT_FIELD(StartRole, start, StartRole::Random, "Starts as");
    MEALKIT_FIELD(mealkit::RowRef<CharacterSet>, set, {}, "Character set");
    MEALKIT_FIELD(mealkit::RowRef<PerkKind>, taggerPerk, {}, "Tagger perk");
    MEALKIT_FIELD(mealkit::RowRef<PerkKind>, mobilityPerk, {}, "Mobility perk");
    MEALKIT_FIELD(mealkit::RowRef<PerkKind>, wildcardPerk, {}, "Wildcard perk");
    MEALKIT_FIELD(bool, plain, false, "Plain: no perks and no ability (base rule tests)");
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
