#include "view/Hud.h"

#include "sim/Interact.h"

#include <algorithm>

using namespace mealkit;

namespace fusetag {
namespace {

u32 rowOrder(const PlayerSlot& p) { return p.role == Role::Tagger ? 0u : p.role == Role::Survivor ? 1u : 2u; }

} // namespace

namespace {

std::string firstToken(const std::string& list) { return list.substr(0, list.find(' ')); }

// Short names for what players read on a key cap
std::string shortKeyName(const std::string& name) {
    static const std::pair<const char*, const char*> kNames[] = {
        {"Left", "LMB"}, {"Right", "RMB"}, {"Middle", "MMB"}, {"Control", "Ctrl"}, {"RightTrigger", "RT"}, {"LeftTrigger", "LT"},
        {"RightShoulder", "RB"}, {"LeftShoulder", "LB"}, {"LeftThumb", "L3"}, {"RightThumb", "R3"}};
    for (const auto& [from, to] : kNames)
        if (name == from) return to;
    return name;
}

void fillPrompt(const Interaction& i, const mealkit::loc::Strings& strings, const std::string& key, bool& show, std::string& keyOut,
                std::string& text, bool& blocked) {
    show = i.kind != InteractKind::None;
    keyOut = key;
    text.clear();
    blocked = i.blocked != InteractBlock::None;
    if (!show) return;
    text = strings.get(interactStringKey(i.kind));
    if (blocked) text += " - " + strings.get(interactBlockStringKey(i.blocked));
}

} // namespace

std::string bindingLabel(const input::Actions& actions, std::string_view action) {
    for (u32 index = 0; index < actions.count(); ++index) {
        if (actions.id(index) != action) continue;
        const input::Action& b = actions.binding(index);
        const bool pad = actions.lastDevice() == input::Device::Gamepad && !b.pad.empty();
        if (pad) return shortKeyName(firstToken(b.pad));
        if (!b.keys.empty()) return shortKeyName(firstToken(b.keys));
        if (!b.mouse.empty()) return shortKeyName(firstToken(b.mouse));
        return shortKeyName(firstToken(b.pad));
    }
    return {};
}

void fillHud(const World& world, u32 local, const SeatNames& names, const PlayerColors& colors, const loc::Strings& strings,
             const input::Actions& actions, HudVm& vm) {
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
    bool taggerHeader = false;
    for (u32 order : {1u, 2u, 0u}) // const-ok: rowOrder values: survivors, escaped, then taggers at the bottom
        for (u32 slot = 0; slot < state.playerCount; ++slot) {
            const PlayerSlot& p = state.slots[slot];
            if (!p.connected || rowOrder(p) != order) continue;
            PlayerRowVm& row = vm.players[vm.playersCount++];
            row.name = names[slot];
            row.color = colors[slot % colors.size()];
            row.setColor = p.setId < world.tables.sets.size() ? world.tables.sets[p.setId].uiColor : Color{};
            row.tagger = p.role == Role::Tagger;
            row.firstTagger = row.tagger && !taggerHeader;
            taggerHeader |= row.tagger;
            row.healthy = p.role == Role::Survivor && p.health == Health::Healthy;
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
    vm.prompt1 = vm.prompt2 = false;
    vm.prompt1Blocked = vm.prompt2Blocked = false;
    vm.showProgress = false;
    vm.progress = 0.0f;
    vm.progressLabel.clear();
    vm.attackReady = 1.0f;
    vm.abilityReady = 1.0f;
    vm.abilityName.clear();
    vm.perks.clear();
    vm.perkChipsCount = 0;
    vm.objective.clear();
    vm.survivorsLeft.clear();
    vm.exhaust = 0.0f;
    vm.exhausted = false;
    vm.terror = 0.0f;
    vm.herbsCount = 0;
    vm.showStir = false;
    vm.skill = false;
    vm.skillWarn = false;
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
    // Remaining survivors and the goal of my role
    u32 survivorsLeft = 0;
    for (u32 i = 0; i < state.playerCount; ++i) survivorsLeft += state.slots[i].connected && state.slots[i].role == Role::Survivor ? 1u : 0u;
    vm.survivorsLeft = strings.format("hud.survivorsLeft", {{"n", std::to_string(survivorsLeft)}});
    vm.objective = strings.get(me->role == Role::Tagger ? "hud.objective.tagger" : "hud.objective.survivor");
    // All three of my perks (gray while they don't work in my role), and the ones that do work by name
    static const Color kKindColors[] = {Color::rgb(200, 16, 46), Color::rgb(46, 196, 182), Color::rgb(233, 196, 106)}; // tagger / mobility / wildcard
    for (u32 index : {me->taggerPerk, me->mobilityPerk, me->wildcardPerk}) {
        if (index >= world.tables.perks.size()) continue;
        const PerkKind& k = world.tables.perks[index];
        const bool works = (k.slot == PerkSlot::Tagger) == (me->role == Role::Tagger);
        PerkChipVm& chip = vm.perkChips[vm.perkChipsCount++];
        chip.name = strings.get("perk." + world.tables.perks.ids[index]);
        chip.icon = "ui/icons/perk_" + world.tables.perks.ids[index] + ".png";
        chip.color = kKindColors[static_cast<u32>(k.slot) % 3u]; // const-ok: three kinds
        chip.working = works;
        chip.notWorking = !works;
        if (!works) continue;
        if (!vm.perks.empty()) vm.perks += "  ";
        vm.perks += strings.get("perk." + world.tables.perks.ids[index]);
    }
    vm.exhausted = me->exhaust > 0 && me->role == Role::Survivor; // exhaustion perks are survivor perks
    vm.exhaust = static_cast<f32>(me->exhaust) / static_cast<f32>(std::max(world.tuning.exhaustTime.value, 1u));
    if (inTerrorRadius(world, local))
        vm.terror = 1.0f - nearestTaggerDistance(state, local) / std::max(world.tuning.terrorRadius, 0.01f);
    if (me->role == Role::Tagger) {
        if (me->setId < world.tables.sets.size()) {
            const CharacterSet& set = world.tables.sets[me->setId];
            const u32 left = me->abilityReady.remaining(state.tick);
            vm.abilityReady = 1.0f - std::min(1.0f, static_cast<f32>(left) / static_cast<f32>(std::max(set.abilityCooldown.value, 1u)));
            vm.abilityName = strings.get("ability." + world.tables.sets.ids[me->setId]);
        }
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
            const u32 zone = std::min(skillZoneTicks(world, local), static_cast<u32>(needle));
            const u32 great = std::min(world.tuning.skillGreat.value, zone);
            vm.skill = true;
            vm.skillWarn = state.tick + 1 < me->skillStart; // announced, the needle hasn't started
            vm.skillNeedle = vm.skillWarn ? 0.0f : std::min(1.0f, static_cast<f32>(state.tick + 1 - me->skillStart) / needle);
            vm.skillBefore = static_cast<f32>(me->skillZone) / needle;
            vm.skillGreat = static_cast<f32>(great) / needle;
            vm.skillZone = static_cast<f32>(zone - great) / needle; // the rest of the zone after the great part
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
    if (playing && me && !vm.showProgress) {
        const Interactions found = findInteractions(world, local);
        fillPrompt(found.primary, strings, bindingLabel(actions, "primary"), vm.prompt1, vm.prompt1Key, vm.prompt1Text, vm.prompt1Blocked);
        fillPrompt(found.quick, strings, bindingLabel(actions, "fast"), vm.prompt2, vm.prompt2Key, vm.prompt2Text, vm.prompt2Blocked);
    }
}

} // namespace fusetag
