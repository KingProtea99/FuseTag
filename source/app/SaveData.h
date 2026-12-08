#pragma once

#include "mealkit/core/Reflect.h"
#include "mealkit/core/Types.h"

#include <string>

// Progress data (mealkit/game/Save.h): saves/progress.save in the user folder. Only records that persist outside matches; the simulation doesn't read it.
// Adding or removing fields still reads old files (missing fields get defaults). When a meaning changes, bump kSaveVersion.
namespace fusetag {

inline constexpr mealkit::u32 kSaveVersion = 1;

MEALKIT_STRUCT(SaveData) {
    MEALKIT_FIELD(mealkit::u32, matchesStarted, 0, "시작한 매치 수");
    MEALKIT_FIELD(mealkit::u32, lobbyChoice, 0, "로비에서 고른 것 (FlowGame::choices 번호, 다음 매치의 로드아웃)");
    MEALKIT_FIELD(mealkit::u32, perkTagger, 0, "고른 술래 퍽 (술래 퍽 4개 중 번호, 다음 매치의 로드아웃)");
    MEALKIT_FIELD(mealkit::u32, perkMobility, 0, "고른 기동력 퍽 (4개 중 번호)");
    MEALKIT_FIELD(mealkit::u32, perkWildcard, 0, "고른 변수 퍽 (4개 중 번호)");
    MEALKIT_FIELD(std::string, playerName, {}, "로비에 보이는 내 이름 (비어 있으면 계정·사용자 이름)");
};

} // namespace fusetag
