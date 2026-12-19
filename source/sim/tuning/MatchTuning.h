#pragma once

#include "mealkit/core/Reflect.h"
#include "sim/tuning/TuningAccess.h"

namespace fusetag {

// 경기 흐름
MEALKIT_STRUCT(MatchTuning) {
    // Match (source module matchflow/sim/MatchFlow.h): one round, ends when no survivors are left or time runs out
    MEALKIT_FIELD(mealkit::Ticks, countdown, mealkit::Ticks::seconds(3.0f), "시작 카운트다운 (초, 0이면 없음)");
    MEALKIT_FIELD(mealkit::Ticks, roundEndDelay, mealkit::Ticks::seconds(4.0f), "판이 끝나고 결과까지 (초)");
    MEALKIT_FIELD(mealkit::u32, rounds, 1, "판 수");
    MEALKIT_FIELD(mealkit::u32, minPlayers, 1, "이만큼 모일 때까지 대기");
    MEALKIT_FIELD(mealkit::u32, botFill, 8, "봇으로 채울 인원 (사람 포함, 최대 8)");
    MEALKIT_FIELD(mealkit::Ticks, matchTime, mealkit::Ticks::seconds(600.0f), "한 판 시간 (초, 화면에 시간은 안 보임)");
    MEALKIT_FIELD(mealkit::u32, endgameSurvivors, 2, "막판 단축: 남은 생존자가 이 이하가 되면");
    MEALKIT_FIELD(mealkit::Ticks, endgameTime, mealkit::Ticks::seconds(180.0f), "막판 단축: 남은 시간을 이만큼으로 (초)");
    MEALKIT_FIELD(mealkit::u32, taggerCount, 2, "술래 수");
    MEALKIT_FIELD(mealkit::Ticks, startHold, mealkit::Ticks::seconds(3.0f), "시작 술래가 묶여 있는 시간 (초)");
};

template <>
const MatchTuning& tuningOf<MatchTuning>(const World& world);

} // namespace fusetag
