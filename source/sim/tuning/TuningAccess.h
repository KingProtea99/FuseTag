#pragma once

// Reads one system's tuning struct from a World: tuningOf<AttackTuning>(world).range. World.h only forward-declares Tuning, so a system
// file includes just the sim/tuning/<Name>Tuning.h of the groups it reads, and editing another group's header doesn't recompile it.
// Each group header declares its specialization; sim/Tuning.cpp defines them (the only place that sees the whole Tuning).
namespace fusetag {

struct World;

template <class T>
const T& tuningOf(const World& world);

} // namespace fusetag
