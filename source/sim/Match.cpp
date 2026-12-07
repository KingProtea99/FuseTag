// Match flow: the matchflow module's matchflow::advanceMatch decides phases (waiting → countdown → playing → round end → results)
// from tuning rules; this file calls the game's own functions on each transition.
// Rules v2: one round of matchTime. taggerCount random players start as taggers (held for startHold), the rest as survivors.
// The round ends when no survivors are left (all escaped, or only taggers remain) or time runs out; when the survivors left drop
// to endgameSurvivors, more than endgameTime left is cut to endgameTime. Escaping wins (score by escape order), everyone else loses.
// All peers reach the same phase on the same tick (state field). The screen flow (app/) only reads the phase.
#include "sim/Systems.h"

namespace fusetag {
namespace {

using matchflow::FlowEvent;

std::array<matchflow::MatchPlayer, mealkit::session::kMaxPlayers> matchPlayers(const World& world) {
    std::array<matchflow::MatchPlayer, mealkit::session::kMaxPlayers> players{};
    for (u32 i = 0; i < world.state.playerCount; ++i) {
        players[i].present = world.state.slots[i].connected;
        players[i].alive = true;
        players[i].score = world.state.slots[i].score;
    }
    return players;
}

// taggerCount distinct random players from the match seed become taggers (held for startHold)
void pickTaggers(World& world) {
    WorldState& s = world.state;
    const Tuning& t = world.tuning;
    u32 pool[mealkit::session::kMaxPlayers];
    u32 count = 0;
    for (u32 slot = 0; slot < s.playerCount; ++slot)
        if (isSurvivor(s.slots[slot])) pool[count++] = slot;
    const u32 taggers = count > 1 ? std::min(t.taggerCount, count - 1) : 0u; // at least one survivor
    for (u32 i = 0; i < taggers; ++i) {
        const u32 k = i + s.rng.below(count - i);
        std::swap(pool[i], pool[k]);
        PlayerSlot& p = s.slots[pool[i]];
        p.role = Role::Tagger;
        p.hold.start(s.tick, t.startHold);
        p.abilityReady.start(s.tick, t.startHold);
        world.events.push(makeEvent(EventKind::NewTagger, static_cast<u8>(pool[i]), pawnAt(s, pool[i]), 0.0f));
    }
}

void startRound(World& world) {
    WorldState& s = world.state;
    s.roundStart = s.tick;
    s.matchEnd = s.tick + world.tuning.matchTime.value;
    s.endgame = false;
    pickTaggers(world);
}

void setUpNextRound(World& world) {
    if (world.state.flow.round == 0) return; // round 1 was set up by World::reset
    resetRound(world);
    respawnAll(world);
}

void handle(World& world, FlowEvent event) {
    switch (event) {
    case FlowEvent::CountdownStart: setUpNextRound(world); break;
    case FlowEvent::RoundStart:
        if (world.rules.countdown == 0 && world.state.flow.round > 1) setUpNextRound(world); // flow.round is already the new one
        startRound(world);
        world.events.push(makeEvent(EventKind::MatchStart, kNoPlayer, {}, 0.0f));
        break;
    case FlowEvent::MatchEnd: world.events.push(makeEvent(EventKind::MatchEnd, kNoPlayer, {}, 0.0f)); break;
    case FlowEvent::RoundEnd:
    case FlowEvent::None: break;
    }
}

} // namespace

matchflow::MatchRules matchRules(const Tuning& t) {
    matchflow::MatchRules r;
    r.minPlayers = t.minPlayers;
    r.countdown = t.countdown.value;
    r.roundEndDelay = t.roundEndDelay.value;
    r.rounds = t.rounds;
    return r;
}

void resetRound(World& world) {
    WorldState& s = world.state;
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        mealkit::reflect::resetRoundFields(p); // the MEALKIT_ROUND_FIELDs of PlayerSlot: healthy survivors, no timers
        Pawn* pawn = s.pawns.get(p.pawn);
        if (pawn && pawn->ghost) setGhost(world, slot, false);
    }
    s.escapedCount = 0;
    s.endgame = false;
    for (auto [id, herb] : s.dropped) s.dropped.destroy(id);
    for (u32 i = 0; i < s.herbSpotCount; ++i) {
        HerbSpot& spot = s.herbSpots[i];
        spot.stock = spot.maxStock;
        spot.progress = 0;
        spot.refillAt = {};
    }
    for (u32 i = 0; i < s.cauldronCount; ++i) {
        s.cauldrons[i].user = kNoSlot;
        s.cauldrons[i].lockout = {};
    }
    for (u32 slot = 0; slot < s.playerCount; ++slot)
        for (u32& c : s.slots[slot].statueChoices) c = kNoSlot;
    for (u32 i = 0; i < s.windowCount; ++i) s.windows[i].user = kNoSlot;
    for (u32 i = 0; i < s.cabinetCount; ++i) {
        s.cabinets[i].occupant = kNoSlot;
        s.cabinets[i].user = kNoSlot;
        s.cabinets[i].openedAt = 0;
    }
    for (u32 i = 0; i < s.barrierCount; ++i) {
        BarrierSpot& b = s.barriers[i];
        if (b.body != mealkit::physics::kInvalidBody) world.physics.destroy(b.body);
        b.body = mealkit::physics::kInvalidBody;
        b.state = BarrierState::Down;
        b.user = kNoSlot;
    }
    resetRules(world);
}

void startMatch(World& world) {
    handle(world, matchflow::startMatchFlow(world.state.flow, world.rules, world.state.tick, matchPlayers(world)));
}

void updateMatch(World& world) {
    WorldState& s = world.state;
    handle(world, matchflow::advanceMatch(s.flow, world.rules, s.tick, matchPlayers(world)));
    if (s.flow.phase == MatchPhase::Countdown) { // 3, 2, 1
        const u32 left = s.flow.phaseEnd.remaining(s.tick);
        if (left > 0 && left % world.tickRate == 0)
            world.events.push(makeEvent(EventKind::Countdown, kNoPlayer, {}, static_cast<f32>(left / world.tickRate)));
    }
}

void checkMatchEnd(World& world) {
    WorldState& s = world.state;
    const Tuning& t = world.tuning;
    if (!matchPlaying(world)) return;
    const u32 left = survivorsLeft(s);
    // Endgame: few survivors left and more than endgameTime to go → endgameTime left
    if (!s.endgame && left <= t.endgameSurvivors && s.matchEnd > s.tick + t.endgameTime.value) {
        s.matchEnd = s.tick + t.endgameTime.value;
        s.endgame = true;
        world.events.push(makeEvent(EventKind::EndgameStart, kNoPlayer, {}, static_cast<f32>(left)));
    }
    if (left > 0 && s.tick + 1 < s.matchEnd) return;
    // Results: escaped players by escape order (first out scores highest), the rest 0
    for (u32 slot = 0; slot < s.playerCount; ++slot) {
        PlayerSlot& p = s.slots[slot];
        p.score = p.escapeOrder > 0 ? s.playerCount + 1u - p.escapeOrder : 0u;
        p.lunge = 0;
        if (p.action != Action::None) cancelAction(world, slot);
    }
    handle(world, matchflow::finishRound(s.flow, world.rules, s.tick, matchflow::kNoSide));
}

bool matchPlaying(const World& world) { return world.state.flow.phase == MatchPhase::Playing; }

} // namespace fusetag
