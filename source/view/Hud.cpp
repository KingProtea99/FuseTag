#include "view/Hud.h"

#include <algorithm>

using namespace mealkit;

namespace fusetag {
namespace {

u32 rowOrder(const PlayerSlot& p) { return p.role == Role::Tagger ? 0u : p.role == Role::Survivor ? 1u : 2u; }

} // namespace

void fillHud(const World& world, u32 local, const SeatNames& names, const PlayerColors& colors, const loc::Strings& strings,
             HudVm& vm) {
    const WorldState& state = world.state;
    const u32 rate = reflect::tickRate();
    const u32 left = state.flow.phaseEnd.remaining(state.tick);
    const bool playing = state.flow.phase == MatchPhase::Playing;
    vm.playing = playing;
    vm.countdown = state.flow.phase == MatchPhase::Countdown ? (left + rate - 1) / rate : 0;
    const u32 matchLeft = playing && state.matchEnd > state.tick ? state.matchEnd - state.tick : 0u;
    vm.timeLeft = static_cast<f32>(matchLeft) / static_cast<f32>(rate);
    vm.endgame = playing && state.endgame;

    vm.playersCount = 0;
    for (u32 order = 0; order < 3; ++order) // const-ok: tagger, survivor, escaped
        for (u32 slot = 0; slot < state.playerCount; ++slot) {
            const PlayerSlot& p = state.slots[slot];
            if (!p.connected || rowOrder(p) != order) continue;
            PlayerRowVm& row = vm.players[vm.playersCount++];
            row.name = names[slot];
            row.color = colors[slot % colors.size()];
            row.tagger = p.role == Role::Tagger;
            row.escaped = p.role == Role::Escaped;
            row.vulnerable = p.role == Role::Survivor && p.health == Health::Vulnerable;
            row.downed = p.role == Role::Survivor && p.health == Health::Downed;
            row.you = slot == local;
        }

    const bool mine = local < state.playerCount;
    const PlayerSlot* me = mine ? &state.slots[local] : nullptr;
    vm.meTagger = playing && me && me->role == Role::Tagger;
    vm.meSurvivor = playing && me && me->role == Role::Survivor;
    vm.matchOver = state.flow.phase == MatchPhase::RoundEnd;
    vm.setName = me && me->setId < world.sets.size()
                     ? strings.get("set." + world.sets.ids[me->setId] + (me->role == Role::Tagger ? ".tagger" : ".survivor"))
                     : std::string{};
    vm.myState.clear();
    vm.showProgress = false;
    vm.progress = 0.0f;
    vm.progressLabel.clear();
    vm.attackReady = 1.0f;
    if (!playing || !me) return;
    if (me->role == Role::Tagger) {
        if (!me->hold.ready(state.tick)) vm.myState = strings.get("hud.state.held");
        else if (!me->attackCooldown.ready(state.tick)) vm.myState = strings.get("hud.state.cooldown");
        const u32 cd = me->attackCooldown.remaining(state.tick);
        const u32 total = std::max(world.tuning.hitCooldown.value, 1u);
        vm.attackReady = 1.0f - std::min(1.0f, static_cast<f32>(cd) / static_cast<f32>(total));
    } else if (me->role == Role::Survivor) {
        vm.myState = strings.get(me->health == Health::Downed       ? "hud.state.downed"
                                 : me->health == Health::Vulnerable ? "hud.state.vulnerable"
                                                                    : "hud.state.healthy");
    }
    if (me->action != Action::None) {
        vm.showProgress = true;
        vm.progress = actionFraction(world, local);
        vm.progressLabel = strings.get(me->action == Action::Grab ? "hud.action.grab" : "hud.action.heal");
    } else if (me->role == Role::Survivor && me->health == Health::Downed) {
        vm.showProgress = true;
        vm.progress = recoverFraction(world, local);
        vm.progressLabel = strings.get("hud.action.recover");
    }
}

} // namespace fusetag
