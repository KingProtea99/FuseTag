#include "sim/Tuning.h"
#include "sim/World.h"
#include "sim/tuning/EngineTuning.h"

#include <cstring>
#include <new>
#include <type_traits>

// World's tuning storage (World.h) and the group accessors declared in sim/tuning/*.h (see Tuning.h)
namespace fusetag {

static_assert(sizeof(Tuning) <= World::kTuningBytes, "raise World::kTuningBytes");
static_assert(alignof(Tuning) <= 16, "raise the alignment of World::tuningBytes");
static_assert(std::is_trivially_copyable_v<Tuning>, "the tuning bytes are copied in as plain data");

World::World() {
    const Tuning defaults;
    std::memcpy(tuningBytes, &defaults, sizeof(Tuning)); // the default values until reset() copies the project's tuning in
}
World::~World() = default;
Tuning& World::tuningRef() { return *std::launder(reinterpret_cast<Tuning*>(tuningBytes)); }
const Tuning& World::tuningRef() const { return *std::launder(reinterpret_cast<const Tuning*>(tuningBytes)); }

template <>
const MatchTuning& tuningOf<MatchTuning>(const World& world) {
    return world.tuningRef().match;
}

template <>
const HealthTuning& tuningOf<HealthTuning>(const World& world) {
    return world.tuningRef().health;
}

template <>
const SwapTuning& tuningOf<SwapTuning>(const World& world) {
    return world.tuningRef().swap;
}

template <>
const AttackTuning& tuningOf<AttackTuning>(const World& world) {
    return world.tuningRef().attack;
}

template <>
const KnockTuning& tuningOf<KnockTuning>(const World& world) {
    return world.tuningRef().knock;
}

template <>
const BloodlustTuning& tuningOf<BloodlustTuning>(const World& world) {
    return world.tuningRef().bloodlust;
}

template <>
const CauldronTuning& tuningOf<CauldronTuning>(const World& world) {
    return world.tuningRef().cauldron;
}

template <>
const WindowTuning& tuningOf<WindowTuning>(const World& world) {
    return world.tuningRef().window;
}

template <>
const InfoTuning& tuningOf<InfoTuning>(const World& world) {
    return world.tuningRef().info;
}

template <>
const PerkTuning& tuningOf<PerkTuning>(const World& world) {
    return world.tuningRef().perk;
}

template <>
const BarrierTuning& tuningOf<BarrierTuning>(const World& world) {
    return world.tuningRef().barrier;
}

template <>
const ExitTuning& tuningOf<ExitTuning>(const World& world) {
    return world.tuningRef().exit;
}

template <>
const EscapeTuning& tuningOf<EscapeTuning>(const World& world) {
    return world.tuningRef().escape;
}

template <>
const PushTuning& tuningOf<PushTuning>(const World& world) {
    return world.tuningRef().push;
}

template <>
const SpeedTuning& tuningOf<SpeedTuning>(const World& world) {
    return world.tuningRef().speed;
}

template <>
const PawnTuning& tuningOf<PawnTuning>(const World& world) {
    return world.tuningRef().pawn;
}

template <>
const BotTuning& tuningOf<BotTuning>(const World& world) {
    return world.tuningRef().bot;
}

template <>
const SceneTuning& tuningOf<SceneTuning>(const World& world) {
    return world.tuningRef().scene;
}

template <>
const mealkit::sim::MoveTuning& tuningOf<mealkit::sim::MoveTuning>(const World& world) {
    return world.tuningRef().move;
}
template <>
const mealkit::sim::NavBakeSettings& tuningOf<mealkit::sim::NavBakeSettings>(const World& world) {
    return world.tuningRef().nav;
}

} // namespace fusetag
