#pragma once

#include "sim/World.h"

namespace fusetag {

matchflow::MatchRules matchRules(const Tuning& tuning); // tuning → flow rules (World::reset, setTuning)
void resetRound(World& world);         // before a round: everyone a healthy survivor
void startMatch(World& world);         // match start: waiting/countdown (World::reset)
void updateMatch(World& world);        // phase changes (at the start of step, after commands)
void checkMatchEnd(World& world);      // no survivors left or time up → results; endgame shortening
bool matchPlaying(const World& world); // in play (input only then)

} // namespace fusetag
