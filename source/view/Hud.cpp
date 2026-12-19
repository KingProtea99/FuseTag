#include "view/Hud.h"
#include "sim/Queries.h"

#include "sim/Interact.h"
#include "view/ViewTuning.h"
#include "sim/tuning/AttackTuning.h"
#include "sim/tuning/CauldronTuning.h"
#include "sim/tuning/InfoTuning.h"
#include "sim/tuning/PawnTuning.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace mealkit;

namespace fusetag {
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

// The mouse picture for an action bound to a mouse button only (a key or the gamepad shows its cap text), empty if none
std::string mouseIcon(const input::Actions& actions, std::string_view action) {
    for (u32 index = 0; index < actions.count(); ++index) {
        if (actions.id(index) != action) continue;
        const input::Action& b = actions.binding(index);
        if (actions.lastDevice() == input::Device::Gamepad && !b.pad.empty()) return {};
        if (!b.keys.empty()) return {};
        const std::string button = firstToken(b.mouse);
        if (button == "Left") return "ui/icons/mouse_left.png";
        if (button == "Right") return "ui/icons/mouse_right.png";
        if (button == "Middle") return "ui/icons/mouse_middle.png";
        return {};
    }
    return {};
}

void fillPrompt(const Interaction& i, const mealkit::loc::Strings& strings, const std::string& key, const std::string& icon, bool& show,
                std::string& keyOut, bool& mouse, std::string& iconOut, std::string& text, bool& blocked) {
    show = i.kind != InteractKind::None;
    keyOut = key;
    iconOut = icon;
    mouse = !icon.empty();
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

// ---------------------------------------------------------------- top bar

namespace {

// The cooldown pie on a chip: frame n of 32 = n/32 of the time gone (art/ui/make_hud_icons.py), the seconds left in the middle
void fillCooldown(PerkChipVm& chip, u32 ticksLeft, u32 ticksTotal, u32 rate) {
    chip.cooling = ticksLeft > 0;
    const f32 gone = 1.0f - std::min(1.0f, static_cast<f32>(ticksLeft) / static_cast<f32>(std::max(ticksTotal, 1u)));
    char frame[40];
    std::snprintf(frame, sizeof frame, "ui/icons/cd_%02d.png", std::clamp(static_cast<int>(gone * 32.0f), 0, 31)); // const-ok: 32 pie frames
    chip.cdFrame = frame;
    chip.cdText = std::to_string((ticksLeft + rate - 1) / std::max(rate, 1u));
}

// The file name of a model without folder and extension: "models/characters/forms/flame_tagger.glb" -> "flame_tagger"
std::string stem(const std::string& path) {
    const size_t slash = path.find_last_of('/');
    const size_t from = slash == std::string::npos ? 0 : slash + 1;
    const size_t dot = path.find_last_of('.');
    return path.substr(from, dot == std::string::npos || dot < from ? std::string::npos : dot - from);
}

// The portrait of what a player looks like now (assets/ui/portraits, art/blender/render_portraits.py): the set's form, or the chosen statue
std::string portraitPath(const World& world, const PlayerSlot& p) {
    if (p.role == Role::Escaped && p.statueLook < world.tables.statues.size() && !world.tables.statues[p.statueLook].model.empty())
        return "ui/portraits/" + stem(world.tables.statues[p.statueLook].model) + ".png";
    if (p.role == Role::Escaped) return "ui/portraits/statue_stone.png"; // still choosing: plain stone
    if (p.setId >= world.tables.sets.size()) return "ui/portraits/flame_survivor.png";
    const CharacterSet& set = world.tables.sets[p.setId];
    const std::string& model = p.role == Role::Tagger ? set.taggerModel : set.survivorModel;
    return "ui/portraits/" + (model.empty() ? world.tables.sets.ids[p.setId] + (p.role == Role::Tagger ? "_tagger" : "_survivor") : stem(model)) + ".png";
}

void fillBar(const World& world, u32 local, const SeatNames& names, HudVm& vm) {
    const WorldState& state = world.state;
    vm.barCount = 0;
    for (u32 slot = 0; slot < state.playerCount && vm.barCount < vm.bar.size(); ++slot) { // seats 1..8 in order
        const PlayerSlot& p = state.slots[slot];
        if (!p.connected) continue;
        BarCardVm& c = vm.bar[vm.barCount++];
        c = BarCardVm{};
        c.name = names[slot];
        c.portrait = portraitPath(world, p);
        c.tagger = p.role == Role::Tagger;
        c.escaped = p.role == Role::Escaped;
        c.you = slot == local && !c.tagger && !c.escaped;
        c.youTagger = slot == local && c.tagger;
        c.plain = !c.tagger && !c.escaped && !c.you;
        c.healthy = p.role == Role::Survivor && p.health == Health::Healthy;
        c.vulnerable = p.role == Role::Survivor && p.health == Health::Vulnerable;
        c.downed = p.role == Role::Survivor && p.health == Health::Downed;
        const bool hasSet = p.setId < world.tables.sets.size();
        if (c.escaped) {
            c.order = "#" + std::to_string(p.escapeOrder);
            continue; // the order covers the card
        }
        if (c.tagger) {
            c.showAbility = hasSet;
            if (hasSet) c.abilityIcon = "ui/icons/ability_" + world.tables.sets.ids[p.setId] + ".png";
        }
    }
}

// The terror radius heart (3.7): three steps by distance, beating at the step's rate; no direction. The red edge pulses only in the near step
void fillHeart(const World& world, u32 local, const ViewTuning& look, f32 dt, HudViewState& st, HudVm& vm) {
    vm.heart = false;
    vm.terror = 0.0f;
    vm.heart = false;
    if (!inTerrorRadius(world, local)) {
        st.beat = 0.0f;
        return;
    }
    const f32 k = terrorFraction(world, local); // 1 at the edge, 0 on top (Soft Step shrinks a tagger's radius; decoys have one too)
    const u32 tier = k <= look.juice.heartNear ? 2u : k <= look.juice.heartMid ? 1u : 0u;
    const f32 bpm[] = {look.juice.heartBpm.x, look.juice.heartBpm.y, look.juice.heartBpm.z};
    const f32 scale[] = {look.juice.heartScale.x, look.juice.heartScale.y, look.juice.heartScale.z};
    const f32 opacity[] = {look.juice.heartOpacity.x, look.juice.heartOpacity.y, look.juice.heartOpacity.z};
    st.beat += dt * bpm[tier] / 60.0f; // const-ok: per minute
    st.beat -= std::floor(st.beat);
    // a beat: a quick swell and a slower fall (lub), a smaller second one a moment later (dub)
    const f32 lub = std::exp(-st.beat * 14.0f), dub = 0.5f * std::exp(-std::fabs(st.beat - 0.18f) * 22.0f); // const-ok: beat shape
    const f32 pulse = std::min(1.0f, lub + dub);
    vm.heart = true;
    vm.heartIcon = "ui/icons/heart_" + std::to_string(tier + 1) + ".png"; // one rune lit per step closer
    vm.heartScale = scale[tier] * (1.0f + look.juice.heartKick * pulse);
    vm.heartOpacity = opacity[tier];
    if (tier == 2u) vm.terror = 0.5f * pulse * (1.0f - k / std::max(look.juice.heartNear, 0.01f)) + 0.15f; // const-ok: faint, stronger closer
}

// The role edge (docs/IMPROVEMENTS_2026-12-09c/04_CAMERA_FX.md 2): only a tagger has one (purple, faint at rest, flashing on becoming the
// tagger); a survivor has none, not even at the start. Turning back into a survivor fades the purple out; gold once on escaping
void fillEdge(const PlayerSlot* me, bool playing, const ViewTuning& look, f32 dt, HudViewState& st, HudVm& vm) {
    const int role = playing && me ? static_cast<int>(me->role) : -1;
    const int tagger = static_cast<int>(Role::Tagger);
    if (role != st.role) {
        if (role == tagger || role == static_cast<int>(Role::Escaped)) st.edgeFlash = 1.0f;
        st.role = role;
    }
    st.edgeFlash = std::max(0.0f, st.edgeFlash - dt / std::max(look.juice.edgeFlashSeconds, 0.01f));
    const f32 flash = st.edgeFlash * st.edgeFlash;
    const f32 on = look.juice.edgeRest + (look.juice.edgeFlash - look.juice.edgeRest) * flash;
    if (role == tagger) st.edgeTagger = on;
    else st.edgeTagger = std::max(0.0f, st.edgeTagger - dt * look.juice.edgeRest / std::max(look.juice.edgeFadeSeconds, 0.01f));
    vm.edgeTagger = playing ? st.edgeTagger : 0.0f;
    vm.edgeSurvivor = 0.0f;
    vm.edgeEscaped = role == static_cast<int>(Role::Escaped) ? look.juice.edgeFlash * flash : 0.0f;
}

// ---------------------------------------------------------------- minimap

// Another player is "seen" when they are inside my view cone, close enough and not behind a wall (a rendering rule: lockstep holds every state)
bool seenOnMap(const World& world, const Pawn& mine, const PlayerSlot& me, const Pawn& other, const ViewTuning& look) {
    const Vec3 d = other.position - mine.position;
    const f32 flat2 = d.x * d.x + d.z * d.z;
    if (flat2 > look.juice.mapSight * look.juice.mapSight) return false;
    if (flat2 > 1.0f) { // const-ok: closer than a metre is always seen
        const f32 inv = 1.0f / std::sqrt(flat2);
        if ((d.x * me.aim.x + d.z * me.aim.z) * inv < look.juice.mapSightCos) return false;
    }
    return lineOfSight(world, mine, other.position);
}

// The level a height is on (0 catacombs, 1 ground, 2 plateau, 3 top), keeping `was` until the height is mapLevelHold past a split
int mapLevelOf(f32 y, const ViewTuning& look, int was) {
    const f32 split[3] = {look.juice.mapLevelSplit.x, look.juice.mapLevelSplit.y, look.juice.mapLevelSplit.z};
    int level = 0;
    while (level < 3 && y > split[level]) ++level;
    if (was >= 0 && was <= 3 && level != was) {
        const f32 edge = level > was ? split[level - 1] : split[level];
        if (std::fabs(y - edge) < look.juice.mapLevelHold) return was;
    }
    return level;
}

const char* const kLevelNames[4] = {"b1", "f1", "f2", "f3"};

// Minimap icons (north up, +x right, +z up; the frame is mapPixels square, centred on me, mapPpm per metre; what is off the frame sits on its
// edge, pointing the way): cauldrons and exit gates everyone knows from the map, other players only while I see them (fading in and out),
// the cauldrons that boiled over for a tagger, and me as an arrow turned to my view. The picture is my level's
// (docs/IMPROVEMENTS_2026-12-09c/08_MAP_UI.md); things on another level carry a small up or down arrow. Holding the map action opens the
// big map in the middle of the screen (the whole map at bigMapScale, on my level; the wheel looks at the others while held)
void fillMap(const World& world, u32 local, const ViewTuning& look, f32 dt, bool bigHeld, f32 wheel, HudViewState& st, HudVm& vm) {
    const WorldState& state = world.state;
    const PlayerSlot& me = state.slots[local];
    const Pawn* mine = playerPawn(state, local);
    vm.mapShow = false;
    vm.mapDotsCount = 0;
    vm.bigMap = false;
    vm.bigDotsCount = 0;
    if (!mine) return;
    const f32 halfHeight = tuningOf<PawnTuning>(world).pawnHalfHeight;
    st.mapLevel = mapLevelOf(mine->position.y - halfHeight, look, st.mapLevel);
    const int myLevel = st.mapLevel;
    vm.mapImage = std::string("ui/minimap_") + kLevelNames[myLevel] + ".png";
    vm.mapOnB1 = myLevel == 0;
    vm.mapOnF1 = myLevel == 1;
    vm.mapOnF2 = myLevel == 2;
    vm.mapOnF3 = myLevel == 3;
    if (bigHeld) {
        if (st.bigLevel < 0) st.bigLevel = myLevel;
        if (wheel > 0.5f) st.bigLevel = std::min(st.bigLevel + 1, 3); // const-ok: one notch
        if (wheel < -0.5f) st.bigLevel = std::max(st.bigLevel - 1, 0); // const-ok: one notch
    } else {
        st.bigLevel = -1;
    }
    struct Item {
        Vec3 at;
        f32 size;
        Color color;
        std::string icon;
        f32 opacity;
    };
    std::vector<Item> items;
    auto add = [&](Vec3 at, f32 size, Color color, const std::string& icon, f32 opacity = 1.0f) { items.push_back({at, size, color, icon, opacity}); };
    const bool survivor = me.role == Role::Survivor;
    const bool escaped = me.role == Role::Escaped;
    for (u32 i = 0; i < state.gateCount; ++i) { // exit gates: everyone knows them; bright once powered
        const GateSpot& g = state.gates[i];
        add(g.center, look.juice.mapGateSize, state.gatesPowered ? look.juice.gatePoweredColor : look.juice.gateColor, "ui/icons/map_gate.png",
            g.open || state.gatesPowered ? 1.0f : 0.6f); // const-ok: dim until powered
    }
    if (state.hatchOpen && state.hatch < state.hatchCount) // the open hatch: everyone hears it
        add(state.hatchSpots[state.hatch], look.juice.mapGateSize, look.juice.hatchOpenColor, "ui/icons/map_hatch.png");
    for (u32 i = 0; i < state.cauldronCount; ++i) {
        const CauldronSpot& c = state.cauldrons[i];
        if (c.done) { // done: dim and gold, nothing left to do there
            add(c.position, look.juice.mapCauldronSize * 0.8f, look.juice.doneColor, "ui/icons/map_cauldron.png", 0.5f); // const-ok: small, dim
            continue;
        }
        if (!(survivor || escaped) && c.revealed.ready(state.tick)) continue; // a tagger only sees the ones that boiled over
        const bool locked = !c.lockout.ready(state.tick);
        add(c.position, look.juice.mapCauldronSize * (c.user != kNoSlot ? 1.2f : 1.0f), locked ? look.juice.lockedColor : look.juice.mapCauldronColor,
              "ui/icons/map_cauldron.png"); // const-ok: a stirred one is a little bigger
    }
    for (u32 slot = 0; slot < session::kMaxPlayers; ++slot) { // other players: only while seen, fading 0.5 s
        f32& seen = st.seen[slot];
        const PlayerSlot& p = state.slots[slot];
        const Pawn* other = slot < state.playerCount && slot != local && p.connected && p.role != Role::Escaped ? playerPawn(state, slot) : nullptr;
        bool visible = other && seenOnMap(world, *mine, me, *other, look);
        // Crows at the last stage give an idle survivor away to taggers (rules v3)
        if (other && me.role == Role::Tagger && p.role == Role::Survivor && crowStage(state, slot) >= 3) visible = true; // const-ok: the last stage
        // Ominous Aura (a tagger's perk): survivors stirring a cauldron past `amount` of brewTime flash on the map for a moment every `time`
        if (const PerkKind* aura = me.role == Role::Tagger ? perkOf(world, local, PerkEffect::OminousAura) : nullptr; aura && other && p.role == Role::Survivor &&
            p.action == Action::Stir && p.actionTarget < state.cauldronCount &&
            static_cast<f32>(state.cauldrons[p.actionTarget].progress) >= aura->amount * static_cast<f32>(tuningOf<CauldronTuning>(world).brewTime.value)) {
            const u32 period = std::max(aura->time.value, 1u);
            visible |= (state.tick % period) < period / 4; // const-ok: on for a quarter of each period
        }
        const f32 step = dt / std::max(look.juice.mapFadeSeconds, 0.01f);
        seen = visible ? std::min(1.0f, seen + step) : std::max(0.0f, seen - step);
        if (seen <= 0.0f || !other) continue;
        const bool tagger = p.role == Role::Tagger;
        add(other->position - Vec3{0.0f, tuningOf<PawnTuning>(world).pawnHalfHeight, 0.0f}, tagger ? look.juice.mapTaggerSize : look.juice.mapSurvivorSize, tagger ? look.juice.taggerColor : Color::rgb(230, 235, 245),
              tagger ? "ui/icons/map_tagger.png" : "ui/icons/map_survivor.png", seen);
    }
    // Me: an arrow turned to where I look, 15 degree steps, last so it is on top, bigger than the others with a white look
    const f32 turn = std::atan2(me.aim.x, me.aim.z) * (180.0f / 3.14159265f); // const-ok: radians to degrees
    const i32 step = static_cast<i32>(std::lround(turn / 15.0f)) % 24;       // const-ok: 24 arrows
    char path[48];
    std::snprintf(path, sizeof path, "ui/icons/map_me_%02d.png", static_cast<int>((step + 24) % 24)); // const-ok: wrap
    add(mine->position - Vec3{0.0f, halfHeight, 0.0f}, look.juice.mapMeSize, Color::rgb(255, 255, 255), path);

    constexpr f32 kIcon = 24.0f; // const-ok: the base size of an icon in hud.ui
    const f32 ppm = look.juice.mapPpm;
    const Vec3 centre = mine->position;
    vm.mapX = look.juice.mapPixels * 0.5f - (centre.x - look.juice.mapMinX) * ppm;
    vm.mapY = look.juice.mapPixels * 0.5f - (look.juice.mapMaxZ - centre.z) * ppm;
    auto emit = [&](const Item& it, int level, MapDotVm& d, f32 x, f32 y) {
        const int at = mapLevelOf(it.at.y, look, -1);
        d.x = x;
        d.y = y;
        d.scale = it.size / kIcon;
        d.color = it.color;
        d.icon = it.icon;
        d.opacity = it.opacity;
        d.up = at > level;
        d.down = at < level;
    };
    for (const Item& it : items) {
        if (vm.mapDotsCount >= vm.mapDots.size()) break;
        const f32 half = it.size * 0.5f;
        const f32 x = std::clamp(look.juice.mapPixels * 0.5f + (it.at.x - centre.x) * ppm, half, look.juice.mapPixels - half) - half;
        const f32 y = std::clamp(look.juice.mapPixels * 0.5f - (it.at.z - centre.z) * ppm, half, look.juice.mapPixels - half) - half;
        emit(it, myLevel, vm.mapDots[vm.mapDotsCount++], x, y);
    }
    vm.mapDots[vm.mapDotsCount - 1].up = vm.mapDots[vm.mapDotsCount - 1].down = false; // me: never marked
    vm.mapShow = true;
    if (st.bigLevel < 0) return;
    vm.bigMap = true;
    vm.bigMapImage = std::string("ui/minimap_") + kLevelNames[st.bigLevel] + ".png";
    vm.bigThumbB1 = st.bigLevel == 0 ? 1.0f : 0.4f; // const-ok: the level shown is full, the others dim
    vm.bigThumbF1 = st.bigLevel == 1 ? 1.0f : 0.4f; // const-ok: same
    vm.bigThumbF2 = st.bigLevel == 2 ? 1.0f : 0.4f; // const-ok: same
    vm.bigThumbF3 = st.bigLevel == 3 ? 1.0f : 0.4f; // const-ok: same
    const f32 big = look.juice.bigMapScale;
    for (const Item& it : items) {
        if (vm.bigDotsCount >= vm.bigDots.size()) break;
        const f32 size = it.size * 1.4f; // const-ok: icons a little bigger on the big map
        Item scaled = it;
        scaled.size = size;
        const f32 x = (it.at.x - look.juice.mapMinX) * big - size * 0.5f;
        const f32 y = (look.juice.mapMaxZ - it.at.z) * big - size * 0.5f;
        emit(scaled, st.bigLevel, vm.bigDots[vm.bigDotsCount++], x, y);
    }
}

} // namespace

namespace {

// World point -> the 1920 x 1080 board; false behind the camera
bool toBoard(const Mat4& viewProj, const Vec3& p, f32& x, f32& y, f32& nx, f32& ny) {
    const f32 cx = p.x * viewProj.m[0][0] + p.y * viewProj.m[1][0] + p.z * viewProj.m[2][0] + viewProj.m[3][0];
    const f32 cy = p.x * viewProj.m[0][1] + p.y * viewProj.m[1][1] + p.z * viewProj.m[2][1] + viewProj.m[3][1];
    const f32 cw = p.x * viewProj.m[0][3] + p.y * viewProj.m[1][3] + p.z * viewProj.m[2][3] + viewProj.m[3][3];
    if (cw <= 0.01f) return false; // const-ok: behind the camera
    nx = cx / cw;
    ny = cy / cw;
    x = (nx * 0.5f + 0.5f) * 1920.0f; // const-ok: the board is 1920 x 1080
    y = (0.5f - ny * 0.5f) * 1080.0f; // const-ok: y grows downward
    return true;
}

// Loud noise notifications for a tagger (docs/IMPROVEMENTS_2026-12-09b.md 6): seen through walls, clamped to the screen's edge when off it
void fillNoises(const World& world, u32 local, const Mat4& viewProj, HudVm& vm) {
    const WorldState& state = world.state;
    vm.noisesCount = 0;
    if (local >= state.playerCount || state.slots[local].role != Role::Tagger) return;
    const PerkKind* ear = perkOf(world, local, PerkEffect::PredatorEar); // Predator's Ear: shown longer
    const u32 lifeTicks = static_cast<u32>(static_cast<f32>(tuningOf<InfoTuning>(world).noiseLife.value) * (ear ? ear->amount : 1.0f));
    const f32 life = static_cast<f32>(std::max(lifeTicks, 1u));
    for (u32 i = 0; i < kMaxNoises && vm.noisesCount < vm.noises.size(); ++i) {
        const NoiseSpot& n = state.noises[i];
        if (n.born == 0 || state.tick + 1 >= n.born + lifeTicks) continue;
        f32 x = 0.0f, y = 0.0f, nx = 0.0f, ny = 0.0f;
        if (!toBoard(viewProj, n.position + Vec3{0.0f, 1.0f, 0.0f}, x, y, nx, ny)) continue; // const-ok: about chest height
        const f32 age = static_cast<f32>(state.tick + 1 - n.born) / life;
        NoiseVm& v = vm.noises[vm.noisesCount++];
        v.x = std::clamp(x, 48.0f, 1872.0f) - 40.0f; // const-ok: kept on screen, the icon is 80 wide
        v.y = std::clamp(y, 48.0f, 1032.0f) - 40.0f; // const-ok: same
        v.opacity = 1.0f - age * age;
        v.scale = 0.7f + 0.5f * std::min(1.0f, age * 4.0f); // const-ok: spreads in the first quarter
    }
}

} // namespace

void fillWorldMarks(const World& world, u32 local, const Mat4& viewProj, HudVm& vm) { fillNoises(world, local, viewProj, vm); }

void fillHud(const World& world, u32 local, const SeatNames& names, const loc::Strings& strings, const input::Actions& actions, const ViewTuning& look,
             f32 dt, HudViewState& st, HudVm& vm) {
    const WorldState& state = world.state;
    const u32 rate = reflect::tickRate();
    const u32 left = state.flow.phaseEnd.remaining(state.tick);
    const bool playing = state.flow.phase == MatchPhase::Playing;
    vm.playing = playing;
    vm.countdown = state.flow.phase == MatchPhase::Countdown ? (left + rate - 1) / rate : 0;
    vm.endgame = playing && state.endgame;

    fillBar(world, local, names, vm);

    const bool mine = local < state.playerCount;
    const PlayerSlot* me = mine ? &state.slots[local] : nullptr;
    vm.meTagger = playing && me && me->role == Role::Tagger;
    vm.meSurvivor = playing && me && me->role == Role::Survivor;
    vm.matchOver = state.flow.phase == MatchPhase::RoundEnd;
    vm.setName = me && me->setId < world.tables.sets.size()
                     ? (me->role == Role::Tagger ? strings.get("set." + world.tables.sets.ids[me->setId]) + " · " + strings.get("set." + world.tables.sets.ids[me->setId] + ".monster")
                                                : strings.get("set." + world.tables.sets.ids[me->setId]))
                     : std::string{};
    vm.prompt1 = vm.prompt2 = false;
    vm.prompt1Blocked = vm.prompt2Blocked = false;
    vm.showProgress = false;
    vm.progress = 0.0f;
    vm.progressLabel.clear();
    vm.attackReady = 1.0f;
    vm.perks.clear();
    vm.perkChipsCount = 0;
    vm.survivorsLeft.clear();
    vm.terror = 0.0f;
    vm.heart = false;
    vm.mapShow = false;
    vm.mapDotsCount = 0;
    vm.showStir = false;
    vm.skill = false;
    vm.skillWarn = false;
    vm.stirPaused = false;
    vm.stirring = vm.stirCw = vm.stirCcw = vm.stirGood = vm.stirFast = vm.stirCheck = false;
    vm.meEscaped = playing && me && me->role == Role::Escaped;
    vm.choosingStatue = vm.meEscaped && me->statueLook == kNoSlot;
    fillEdge(me, playing, look, dt, st, vm);
    vm.crows = 0;
    vm.crowWarn = false;
    vm.collapse = state.collapse;
    vm.powered = state.gatesPowered;
    vm.brewedCount = state.cauldronsDone;
    vm.brewNeeded = cauldronsNeeded(world);
    vm.objective.clear();
    if (!playing || !me) return;
    // The objective line (rules v3): brew, then open a gate, then run; the hatch for the last one
    if (state.collapse)
        vm.objective = strings.get(me->role == Role::Tagger ? "hud.objective.collapseTagger" : "hud.objective.collapse");
    else if (state.hatchOpen && me->role == Role::Survivor)
        vm.objective = strings.get("hud.objective.hatch");
    else if (state.gatesPowered)
        vm.objective = strings.get(me->role == Role::Tagger ? "hud.objective.gatesTagger" : "hud.objective.gates");
    else
        vm.objective = strings.format("hud.objective.brew", {{"done", std::to_string(vm.brewedCount)}, {"need", std::to_string(vm.brewNeeded)}});
    if (me->role == Role::Survivor) {
        const u32 crows = crowStage(state, local);
        vm.crows = crows;
        vm.crowWarn = crows > 0;
        vm.crowIcon = "ui/icons/crow_" + std::to_string(std::clamp(crows, 1u, 3u)) + ".png"; // const-ok: three stages
    }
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
        fillMap(world, local, look, dt, actions.down("map"), actions.axis("zoom"), st, vm); // the statue still sees the map (me and the players I see)
        return;
    }
    // Remaining survivors
    u32 survivorsLeft = 0;
    for (u32 i = 0; i < state.playerCount; ++i) survivorsLeft += state.slots[i].connected && state.slots[i].role == Role::Survivor ? 1u : 0u;
    vm.survivorsLeft = strings.format("hud.survivorsLeft", {{"n", std::to_string(survivorsLeft)}});
    // A tagger's ability comes first: its icon with the cooldown pie
    if (me->role == Role::Tagger && me->setId < world.tables.sets.size()) {
        const CharacterSet& set = world.tables.sets[me->setId];
        PerkChipVm& chip = vm.perkChips[vm.perkChipsCount++];
        chip = PerkChipVm{};
        chip.name = strings.get("ability." + world.tables.sets.ids[me->setId]);
        chip.icon = "ui/icons/ability_" + world.tables.sets.ids[me->setId] + ".png";
        chip.color = look.juice.taggerColor;
        chip.working = true;
        chip.notWorking = false;
        const u32 abilityLeft = me->abilityReady.remaining(state.tick);
        fillCooldown(chip, abilityLeft, std::max(set.abilityCooldown.value, 1u), rate);
    }
    // All three of my perks (gray while they don't work in my role); the exhausting ones show the exhaustion as a cooldown pie
    static const Color kKindColors[] = {Color::rgb(160, 90, 240), Color::rgb(46, 196, 182), Color::rgb(233, 196, 106)}; // tagger / mobility / wildcard
    for (u32 index : {me->taggerPerk, me->mobilityPerk, me->wildcardPerk}) {
        if (index >= world.tables.perks.size()) continue;
        const PerkKind& k = world.tables.perks[index];
        const bool works = (k.slot == PerkSlot::Tagger) == (me->role == Role::Tagger);
        PerkChipVm& chip = vm.perkChips[vm.perkChipsCount++];
        chip = PerkChipVm{};
        chip.name = strings.get("perk." + world.tables.perks.ids[index]);
        chip.icon = "ui/icons/perk_" + world.tables.perks.ids[index] + ".png";
        chip.color = kKindColors[static_cast<u32>(k.slot) % 3u]; // const-ok: three kinds
        chip.working = works;
        chip.notWorking = !works;
        if (!works) continue;
        if (!vm.perks.empty()) vm.perks += "  ";
        vm.perks += strings.get("perk." + world.tables.perks.ids[index]);
        // Exhaustion is a survivor's cooldown (runs down whether running or not: 1.4)
        if (k.exhausts && me->role == Role::Survivor && me->exhaust > 0)
            fillCooldown(chip, me->exhaust, std::max(tuningOf<InfoTuning>(world).exhaustTime.value, 1u), rate);
    }
    if (me->role == Role::Survivor) fillHeart(world, local, look, dt, st, vm);
    // No state is written out (3.4): stars, cracks and the portraits show it
    if (me->role == Role::Tagger) {
        const u32 cd = me->attackCooldown.remaining(state.tick);
        const u32 total = std::max(tuningOf<AttackTuning>(world).hitCooldown.value, 1u);
        vm.attackReady = 1.0f - std::min(1.0f, static_cast<f32>(cd) / static_cast<f32>(total));
    } else {
        vm.stirring = me->action == Action::Stir;
        if (vm.stirring && me->actionTarget < state.cauldronCount) { // the shared progress of the cauldron I stir
            const u32 total = std::max(tuningOf<CauldronTuning>(world).brewTime.value, 1u);
            vm.stir = std::min(1.0f, static_cast<f32>(state.cauldrons[me->actionTarget].progress) / static_cast<f32>(total));
            vm.showStir = true;
        }
        vm.stirPaused = vm.stirring && !me->stirPause.ready(state.tick);
        if (vm.stirring) {
            vm.stirCw = me->stirDir > 0;
            vm.stirCcw = !vm.stirCw;
            vm.stirFast = stirTooFast(world, local);
            vm.stirGood = !vm.stirPaused && !vm.stirFast && !stirTooSlow(world, local);
        }
        if (vm.stirring && me->skillStart != 0) {
            vm.skillWarn = state.tick + 1 < me->skillStart; // announced, not flipped yet
            vm.skill = !vm.skillWarn;
            vm.stirCheck = true;
            const f32 window = static_cast<f32>(std::max(skillZoneTicks(world, local), 1u));
            vm.skillLeft = vm.skill ? std::max(0.0f, 1.0f - static_cast<f32>(state.tick + 1 - me->skillStart) / window) : 1.0f;
        }
    }
    fillMap(world, local, look, dt, actions.down("map"), actions.axis("zoom"), st, vm);
    if (me->action != Action::None) {
        static const char* kLabels[] = {"",
                                        "hud.action.grab",
                                        "hud.action.stir",
                                        "hud.action.kick",
                                        "hud.action.vault",
                                        "hud.action.gate",
                                        "hud.action.raise",
                                        "hud.action.pass",
                                        "hud.action.break"};
        constexpr u32 kCount = sizeof(kLabels) / sizeof(kLabels[0]);
        static_assert(kCount == static_cast<u32>(Action::Break) + 1, "one label per Action");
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
        fillPrompt(found.primary, strings, bindingLabel(actions, "primary"), mouseIcon(actions, "primary"), vm.prompt1, vm.prompt1Key,
                   vm.prompt1Mouse, vm.prompt1Icon, vm.prompt1Text, vm.prompt1Blocked);
        fillPrompt(found.quick, strings, bindingLabel(actions, "fast"), mouseIcon(actions, "fast"), vm.prompt2, vm.prompt2Key,
                   vm.prompt2Mouse, vm.prompt2Icon, vm.prompt2Text, vm.prompt2Blocked);
    }
}

} // namespace fusetag
