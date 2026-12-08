#pragma once

#include "mealkit/core/Reflect.h"
#include "mealkit/core/Types.h"

// Match start data (mealkit/game/Loadout.h): each player picks it before the match (lobby / loadout screen), and the host confirms it
// at start and sends it to everyone. Headless::startWorld reads it and World::reset copies it into the player slot (state);
// the simulation only reads that copy. Sent via memcpy, so no strings.
namespace fusetag {

MEALKIT_STRUCT(Loadout) {
    MEALKIT_FIELD(mealkit::u32, set, 0, "캐릭터 세트 (tables/sets.table 행 번호)");
    MEALKIT_FIELD(mealkit::u32, taggerPerk, 0, "술래 퍽 (tables/perks.table 행 번호; 다른 종류면 그 종류의 첫 행)");
    MEALKIT_FIELD(mealkit::u32, mobilityPerk, 0, "기동력 퍽");
    MEALKIT_FIELD(mealkit::u32, wildcardPerk, 0, "변수 퍽");
};

} // namespace fusetag
