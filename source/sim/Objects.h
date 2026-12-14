#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/Tables.h"

#include <string>

// Scene object kinds declared by the game. Shown in the editor [Add] menu and inspector, and field values are saved in the scene file.
// The World reads them with scene::readObject<T>(entity) when a match starts (sim/World.cpp loadScene).
// Values that differ per map (ranges, counts, heights) go into the position/size/fields of these objects instead of code constants.
namespace fusetag {

// Play area (one per scene): the box the bots' nav grid is baked in and where they pick places to run to
MEALKIT_OBJECT(MatchArea) {
    static constexpr const char* kObjectLabel = "Match area";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
};

// Cauldron: survivors brew it one at a time; the progress is shared, and cauldronsNeeded done power the exit gates (sim/Cauldrons.cpp).
// Its body is a separate solid scene object
MEALKIT_OBJECT(Cauldron) {
    static constexpr const char* kObjectLabel = "Cauldron";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectMarker;
};

// Vault window (area, axis-aligned): the box is the sill, a solid the game creates. Crossed only by vaulting (hold interact) across its
// thin side (sim/Windows.cpp)
MEALKIT_OBJECT(VaultWindow) {
    static constexpr const char* kObjectLabel = "Window";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
    MEALKIT_VIEW_FIELD(std::string, model, {}, "Sill model (view only; a 1 m box, thin side z; empty: the View tuning's windowModel)");
};

// Exit gate (area, axis-aligned): the box is the doorway, a wall while closed. Powered by the cauldrons, a survivor holds the primary
// button next to it for gateOpenTime to open it; a survivor stepping into the open doorway escapes (sim/Exits.cpp)
MEALKIT_OBJECT(ExitGate) {
    static constexpr const char* kObjectLabel = "Exit gate";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
};

// Hatch spot (marker, on the floor): one of these is picked at match start; it opens when hatchSurvivors or fewer survivors are left,
// and a survivor next to it presses Space to escape (sim/Exits.cpp)
MEALKIT_OBJECT(EscapeHatch) {
    static constexpr const char* kObjectLabel = "Hatch";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectMarker;
};

// Magic barrier (area, axis-aligned across a passage): a survivor raises it into a wall there; survivors pass through it, taggers
// break it once (sim/Barriers.cpp)
MEALKIT_OBJECT(Barrier) {
    static constexpr const char* kObjectLabel = "Magic barrier";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
    MEALKIT_VIEW_FIELD(std::string, model, {}, "Raised wall model (view only; a 1 m box, thin side z; empty: the View tuning's barrierModel)");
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

// Water (area): its top face is the water surface. Anyone whose feet are deeper than waterDepth under it wades at waterSpeed
// (sim/Players.cpp); the view draws the surface translucent and splashes where people wade (view/Water.cpp)
MEALKIT_OBJECT(Water) {
    static constexpr const char* kObjectLabel = "Water";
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
