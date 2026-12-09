#pragma once

#include "mealkit/core/Reflect.h"
#include "mealkit/core/Types.h"

// Confirmed command types (mealkit/sim/Commands.h): the view side sends them with sim::sendCommand, and applyCommands processes them at the very start of World::step().
// Sent via memcpy, so no strings/containers.
namespace fusetag {

MEALKIT_ENUM(CheatKind, mealkit::u8, MakeTagger, Hit, Down, Recover, ToggleNavDebug, GiveHerbs, Escape);

// Debug cheats from the F1 window (dev builds only send them; the simulation applies them in every build so replays match)
MEALKIT_STRUCT(DebugCheat) {
    MEALKIT_FIELD(CheatKind, kind, CheatKind::MakeTagger, "종류");
    MEALKIT_FIELD(mealkit::u32, slot, 0, "대상 슬롯");
};

// The escaped player's statue look (0..2 of PlayerSlot::statueChoices; from the choice popup)
MEALKIT_STRUCT(StatueChoice) {
    MEALKIT_FIELD(mealkit::u32, choice, 0, "고른 칸 (0~2)");
};

// The end of a herb mission played on the player's screen (docs/IMPROVEMENTS_2026-12-09b.md 4.1). The simulation gives the herb only
// while the slot is still on that mission at that source, herbMissionMin after it started, with stock left
MEALKIT_STRUCT(HerbMission) {
    MEALKIT_FIELD(mealkit::u32, source, 0, "수급처 (herbSpots 칸)");
    MEALKIT_FIELD(bool, success, false, "성공");
};

} // namespace fusetag
