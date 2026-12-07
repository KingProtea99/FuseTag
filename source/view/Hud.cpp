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
    vm.setName = me && me->setId < world.tables.sets.size()
                     ? strings.get("set." + world.tables.sets.ids[me->setId] + (me->role == Role::Tagger ? ".tagger" : ".survivor"))
                     : std::string{};
    vm.myState.clear();
    vm.showProgress = false;
    vm.progress = 0.0f;
    vm.progressLabel.clear();
    vm.attackReady = 1.0f;
    vm.herbsCount = 0;
    vm.showStir = false;
    vm.skill = false;
    vm.stirPaused = false;
    vm.meEscaped = playing && me && me->role == Role::Escaped;
    vm.choosingStatue = vm.meEscaped && me->statueLook == kNoSlot;
    if (!playing || !me) return;
    const u32 statueRows = world.tables.statues.size();
    if (vm.choosingStatue) {
        std::string* names[] = {&vm.statue0, &vm.statue1, &vm.statue2};
        for (u32 k = 0; k < kStatueChoices; ++k) {
            const u32 row = me->statueChoices[k];
            *names[k] = row < statueRows ? strings.get("statue." + world.tables.statues.ids[row]) : std::string{};
        }
        vm.statueSeconds = (me->statueDeadline.remaining(state.tick) + rate - 1) / rate;
    }
    if (me->role == Role::Escaped) {
        vm.myState = strings.format("hud.state.escaped", {{"order", std::to_string(me->escapeOrder)}});
        return;
    }
    if (me->role == Role::Tagger) {
        if (!me->stunned.ready(state.tick)) vm.myState = strings.get("hud.state.stunned");
        else if (!me->hold.ready(state.tick)) vm.myState = strings.get("hud.state.held");
        else if (!me->attackCooldown.ready(state.tick)) vm.myState = strings.get("hud.state.cooldown");
        const u32 cd = me->attackCooldown.remaining(state.tick);
        const u32 total = std::max(world.tuning.hitCooldown.value, 1u);
        vm.attackReady = 1.0f - std::min(1.0f, static_cast<f32>(cd) / static_cast<f32>(total));
    } else {
        vm.myState = strings.get(hidden(*me)                      ? "hud.state.hidden"
                                 : me->health == Health::Downed     ? "hud.state.downed"
                                 : me->health == Health::Vulnerable ? "hud.state.vulnerable"
                                                                    : "hud.state.healthy");
        // My three herbs, in the set's order
        if (me->setId < world.tables.sets.size()) {
            const CharacterSet& set = world.tables.sets[me->setId];
            for (const auto* ref : {&set.herb1, &set.herb2, &set.herb3}) {
                if (ref->index >= world.tables.herbs.size()) continue;
                HerbSlotVm& h = vm.herbs[vm.herbsCount++];
                h.name = strings.get("herb." + world.tables.herbs.ids[ref->index]);
                h.color = world.tables.herbs[ref->index].color;
                h.have = (me->herbs & (1u << ref->index)) != 0;
            }
        }
        const u32 stirTotal = std::max(world.tuning.stirTime.value, 1u);
        vm.stir = std::min(1.0f, static_cast<f32>(me->stir) / static_cast<f32>(stirTotal));
        vm.showStir = me->stir > 0 || hasAllHerbs(world, local);
        vm.stirPaused = me->action == Action::Stir && !me->stirPause.ready(state.tick);
        if (me->skillStart != 0) {
            const f32 needle = static_cast<f32>(std::max(world.tuning.skillNeedle.value, 1u));
            vm.skill = true;
            vm.skillNeedle = std::min(1.0f, static_cast<f32>(state.tick + 1 - me->skillStart) / needle);
            vm.skillBefore = static_cast<f32>(me->skillZone) / needle;
            vm.skillZone = static_cast<f32>(world.tuning.skillZone.value) / needle;
        }
    }
    if (me->action != Action::None) {
        static const char* kLabels[] = {"",
                                        "hud.action.heal",
                                        "hud.action.grab",
                                        "hud.action.gather",
                                        "hud.action.stir",
                                        "hud.action.kick",
                                        "hud.action.vault",
                                        "hud.action.enter",
                                        "hud.action.leave",
                                        "hud.action.open",
                                        "hud.action.raise",
                                        "hud.action.pass",
                                        "hud.action.break"};
        constexpr u32 kCount = sizeof(kLabels) / sizeof(kLabels[0]);
        vm.showProgress = true;
        vm.progress = actionFraction(world, local);
        vm.progressLabel = strings.get(kLabels[static_cast<u32>(me->action) % kCount]);
    } else if (me->role == Role::Survivor && me->health == Health::Downed) {
        vm.showProgress = true;
        vm.progress = recoverFraction(world, local);
        vm.progressLabel = strings.get("hud.action.recover");
    }
}

} // namespace fusetag
