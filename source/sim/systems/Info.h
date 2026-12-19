#pragma once

#include "sim/World.h"

namespace fusetag {

void updateInfo(World& world);   // who runs, footprints left and fading, exhaustion running down (not while running)
void exhaust(World& world, u32 slot); // an exhaustion perk was used
void perkBoost(World& world, u32 slot, PerkEffect effect); // a speed-boost perk (Trickster) triggers if the slot has it (and isn't exhausted)
bool hasteTick(const World& world, u32 slot);              // Last Breath: this tick the slot's work takes one extra step
// A loud noise notification at `at` (taggers see it through walls for noiseLife; bots hear it). Survivors only: a tagger's noise isn't news
void loudNoise(World& world, u32 slot, const Vec3& at);

} // namespace fusetag
