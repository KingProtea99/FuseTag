#include "app/GameSession.h"
#include "app/Headless.h"
#include "sim/Commands.h"

#include "mealkit/sim/Commands.h"

#include "mealkit/audio/Audio.h"
#include "mealkit/data/Tables.h"
#include "mealkit/feedback/Feedback.h"
#include "mealkit/game/GameData.h"
#include "mealkit/game/Loadout.h"
#include "mealkit/game/Save.h"
#include "mealkit/platform/Window.h"
#include "mealkit/settings/Settings.h"
#include "mealkit/ui/Ui.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#if MEALKIT_DEBUG_UI
#include <imgui.h>
#endif

using namespace mealkit;

namespace fusetag {
namespace {

// Lobby choice = character set, in tables/sets.table row order (strings "set.<id>"); the perks are chosen beside it (ui/lobby.ui)
constexpr const char* kSetKeys[] = {"set.flame", "set.frost", "set.shadow", "set.vine"};

u32 memberSet(const session::LobbyMember& member) {
    Loadout l;
    game::readLobbyLoadout(member, l);
    return l.set;
}

// The choice-th perk row of a kind (the loadout screen lists each kind's perks in table order)
u32 perkRow(const mealkit::sim::Table<PerkKind>& table, PerkSlot kind, u32 choice) {
    u32 n = 0;
    for (u32 i = 0; i < table.size(); ++i) {
        if (table[i].slot != kind) continue;
        if (n++ == choice) return i;
    }
    return 0; // none: the match falls back to the kind's first perk
}

std::string number(f32 v) { // 1.5 → "1.5", 15 → "15"
    char text[32];
    std::snprintf(text, sizeof(text), "%.1f", static_cast<double>(v));
    std::string s = text;
    if (s.size() > 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.resize(s.size() - 2); // const-ok: drop ".0"
    return s;
}

// "perk.<id>.desc" with the numbers of the perk's table row filled in
std::string perkDescription(const loc::Strings& strings, const mealkit::sim::Table<PerkKind>& table, u32 row) {
    if (row >= table.size()) return {};
    const PerkKind& p = table[row];
    const f32 rate = static_cast<f32>(reflect::tickRate());
    return strings.format("perk." + table.ids[row] + ".desc",
                          {{"amount", number(p.amount)},
                           {"amount2", number(p.amount2)},
                           {"time", number(static_cast<f32>(p.time.value) / rate)},
                           {"time2", number(static_cast<f32>(p.time2.value) / rate)},
                           {"pct", number(p.amount * 100.0f)},         // const-ok: percent
                           {"pctMore", number((p.amount - 1.0f) * 100.0f)}, // const-ok: percent
                           {"pctLess", number((1.0f - p.amount) * 100.0f)}, // const-ok: percent
                           {"pct2", number(p.amount2 * 100.0f)},        // const-ok: percent
                           {"pct2Less", number((1.0f - p.amount2) * 100.0f)}}); // const-ok: percent
}

} // namespace

void GameSession::loadPerks() {
    if (m_perksLoaded) return;
    data::loadTable(m_perks);
    m_perksLoaded = true;
}

void GameSession::loadSave(const std::string& userFolder) {
    if (m_saveLoaded) return;
    game::readSave(m_save, userFolder, "progress", kSaveVersion);
    m_saveLoaded = true;
}

// Before the match: the loadout (mealkit/game/Loadout.h): the character set and one perk of each kind from the lobby screen (saved)
void GameSession::lobby(session::Session& session, const game::PlayOptions& options, const std::string& userFolder) {
    loadSave(userFolder);
    if (options.bot) return; // the simulation picks a set for bot-driven players' seats like for bots
    loadPerks();
    Loadout l;
    l.set = m_save.lobbyChoice;
    l.taggerPerk = perkRow(m_perks, PerkSlot::Tagger, m_save.perkTagger);
    l.mobilityPerk = perkRow(m_perks, PerkSlot::Mobility, m_save.perkMobility);
    l.wildcardPerk = perkRow(m_perks, PerkSlot::Wildcard, m_save.perkWildcard);
    game::setLoadout(session, l);
}

void GameSession::start(game::GameContext& ctx, const scene::Scene& scene, const game::PlayOptions& options) {
    m_scene = scene::flattened(scene); // flattens the parent/child hierarchy to world coordinates
    m_sceneSource = &scene;
    m_options = options;
    Tuning tuning;
    game::loadTuning(reflect::typeOf<Tuning>(), &tuning, options.tuningPath);
    const game::MatchInfo match = game::matchInfo(ctx.session); // seed, player count, match data, per-player loadouts
    sim().start(options, game::tickDt(), [&](World& world, u32 physicsThreads) {
        Headless::startWorld(world, match, tuning, m_scene, ctx.models, physicsThreads); // same match start as headless
    });
    m_camera.load(m_scene, ctx.viewTuning<ViewTuning>().camera);
    m_input.clearLatches();
    m_juice.reset();
    m_chars = CharacterView{};
    m_chars.states.load(); // assets/tables/animation.table
    m_frozen = false;
    m_hudVm = {};
    loadSave(ctx.userFolder);
    ++m_save.matchesStarted;
    game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
    ctx.audio.setGlobalParam("tension", 0.0f);
    ctx.audio.playMusic("chase"); // assets/sounds.events: bass first, drums and lead come in with the tension parameter
    if (!ctx.ui.isOpen(m_hud)) m_hud = ctx.ui.open("ui/hud.ui");
    ctx.ui.bind(m_hud, m_hudVm);
}

// Match end (back to lobby, left, disconnected): discard the World and close match screens
void GameSession::stop(game::GameContext& ctx) {
    sim().stop();
    ctx.audio.stopMusic(1.0f);
    if (m_hud) ctx.ui.close(m_hud);
    m_hud = 0;
    m_flow.stop(ctx);
    game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
}

void GameSession::update(game::GameContext& ctx, f64 dt) {
    session::Session& session = ctx.session;
    const ViewTuning& look = ctx.viewTuning<ViewTuning>();
    loadSave(ctx.userFolder);
    // Screen flow: opens screens matching the session phase and handles buttons (menu/lobby/pause/results/chat)
    FlowGame flow;
    flow.playerColors = look.playerColors;
    flow.resultsSeconds = look.resultsSeconds;
    flow.chatShowSeconds = look.chatShowSeconds;
    flow.choices = kSetKeys;
    loadPerks();
    flow.perkDesc[0] = perkDescription(ctx.strings, m_perks, perkRow(m_perks, PerkSlot::Tagger, m_save.perkTagger));
    flow.perkDesc[1] = perkDescription(ctx.strings, m_perks, perkRow(m_perks, PerkSlot::Mobility, m_save.perkMobility));
    flow.perkDesc[2] = perkDescription(ctx.strings, m_perks, perkRow(m_perks, PerkSlot::Wildcard, m_save.perkWildcard));
    flow.memberChoice = memberSet;
    if (sim().started()) {
        const WorldState& s = sim().world().state;
        flow.inMatch = true;
        flow.results = s.flow.phase == MatchPhase::Results;
        flow.playerCount = s.playerCount;
        for (u32 i = 0; i < s.playerCount; ++i) {
            flow.score[i] = s.slots[i].score;
            flow.bots[i] = s.slots[i].bot;
        }
    }
    m_flow.update(ctx, flow, m_save, m_hudVm, m_hud, dt);
    if (m_flow.takeSaveChanged()) game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
    if (!sim().started()) {
        if (ctx.scene && ctx.scene != m_sceneSource) { // the scene shown behind the menu
            m_scene = scene::flattened(*ctx.scene);
            m_sceneSource = ctx.scene;
        }
        return;
    }

    // Statue choice after escaping: the cursor is free to click a look (buttons statue.0..2 → a confirmed command)
    const WorldState& now = sim().world().state;
    const u32 me = session.localPlayer();
    const bool choosing = me < now.playerCount && now.slots[me].role == Role::Escaped && now.slots[me].statueLook == kNoSlot &&
                          now.flow.phase == MatchPhase::Playing;
    for (const ui::Action& a : ctx.ui.actions()) {
        if (!choosing || a.name.rfind("statue.", 0) != 0 || a.name.size() != 8) continue; // const-ok: "statue.N"
        StatueChoice c;
        c.choice = static_cast<u32>(a.name[7] - '0'); // const-ok: the digit after "statue."
        sim::sendCommand(session, c);
    }
    if (!m_flow.blocksInput() && !choosing) { // during pause/chat/results/statue choice: the camera stays
        if (m_camera.control(ctx.window, ctx.actions, look.camera)) m_input.poll(ctx.actions);
        if (ctx.actions.pressed("menu.settings")) ctx.settings.open(); // standard settings screen
    } else
        m_camera.release(ctx.window);
    if (!ctx.feedback.hitStop()) m_viewTime += dt;
    m_chars.states.poll(dt); // edits to animation.table apply while playing // hitstop freezes only the view (the simulation continues)

    // Every confirmed tick: build and send local input, and pass tick events to the feedback table (sound, shake, flash)
    auto sample = [&](u32 tick) {
        GameInput gi = m_input.sample(ctx.actions, m_camera);
        if (m_camera.swallowing || m_camera.waitingClick) gi.buttons = 0; // the click that captures the mouse is not a game input
        if (m_flow.blocksInput()) gi = GameInput{};
        m_input.clearLatches();
        if (m_options.bot) return Headless::botInput(tick, session.localPlayer());
        session::PlayerInput pi;
        std::memcpy(pi.bytes, &gi, sizeof(gi));
        return pi;
    };
    for (u32 i = 0; i < sim().world().state.playerCount; ++i) m_names[i] = Flow::seatName(ctx, flow, i);
    auto onTick = [&](const World& world) {
        const u8 local = static_cast<u8>(session.localPlayer());
        for (const GameEvent& e : world.events) {
            ctx.feedback.trigger(e, local);
            // Event feed (right middle): what I did and what happened to others
            const auto name = [&](u8 slot) { return slot < m_names.size() ? m_names[slot] : std::string{}; };
            switch (e.kind) {
            case EventKind::HerbGathered:
                if (e.player == local) addFeed(ctx.strings.get("feed.herb"), m_viewTime, look);
                break;
            case EventKind::SkillGreat:
                if (e.player == local) addFeed(ctx.strings.get("feed.great"), m_viewTime, look);
                break;
            case EventKind::CauldronFail:
                if (e.player == local) addFeed(ctx.strings.get("feed.fail"), m_viewTime, look);
                break;
            case EventKind::Downed: addFeed(ctx.strings.format("feed.downed", {{"name", name(e.player)}}), m_viewTime, look); break;
            case EventKind::Escaped: addFeed(ctx.strings.format("feed.escaped", {{"name", name(e.player)}}), m_viewTime, look); break;
            case EventKind::Swap:
                addFeed(ctx.strings.format("feed.swap", {{"from", name(e.player)}, {"to", name(e.other)}}), m_viewTime, look);
                break;
            default: break;
            }
            // rows match only "player": the other side of a swap or a hit gets its own reaction
            if (e.kind == EventKind::Swap && e.other == local) ctx.feedback.play("SwapNewTagger", e.position);
            if (e.kind == EventKind::Hit && e.other == local) ctx.feedback.play("HitVictim", e.position);
            if (e.kind == EventKind::VineHit && e.other == local) ctx.feedback.play("VineRooted", e.position);
            m_juice.onEvent(e, world, local, m_viewTime);
        }
    };
    if (!m_flow.pausesSimulation()) sim().update(session, dt, sample, onTick); // pause in solo play halts the match
    fillHud(sim().world(), session.localPlayer(), m_names, look.playerColors, ctx.strings, ctx.actions, m_hudVm);
    // Event feed lines still showing (oldest first)
    m_feed.erase(std::remove_if(m_feed.begin(), m_feed.end(), [&](const FeedLine& l) { return l.until <= m_viewTime; }), m_feed.end());
    m_hudVm.feedCount = 0;
    for (const FeedLine& l : m_feed) m_hudVm.feed[m_hudVm.feedCount++].text = l.text;
    // Role banner: for a moment when the match starts and whenever my role changes (a swap)
    const WorldState& ws = sim().world().state;
    const u32 localSlot = session.localPlayer();
    const int role = ws.flow.phase == MatchPhase::Playing && localSlot < ws.playerCount ? static_cast<int>(ws.slots[localSlot].role) : -1;
    if (role != m_bannerRole) {
        m_bannerRole = role;
        if (role >= 0) m_bannerUntil = m_viewTime + look.bannerSeconds;
    }
    const bool banner = m_viewTime < m_bannerUntil;
    m_hudVm.bannerTagger = banner && m_hudVm.meTagger;
    m_hudVm.bannerSurvivor = banner && m_hudVm.meSurvivor;
}

void GameSession::addFeed(std::string text, f64 now, const ViewTuning& look) {
    if (text.empty()) return;
    m_feed.push_back({std::move(text), now + look.feedSeconds});
    while (m_feed.size() > 5) m_feed.erase(m_feed.begin()); // const-ok: the HUD list holds five
}

void GameSession::buildFrame(game::GameContext& ctx, f64 now, render::FrameParams& frame, render::DrawList& out) {
    const ViewTuning& look = ctx.viewTuning<ViewTuning>();
    if (!sim().started()) { // behind the menu/lobby: slowly circles the scene
        camera::Brain& menu = m_menuCamera.brain;
        menu.setFallback(look.camera.menu);
        camera::BrainInput in;
        in.dt = static_cast<f32>(std::clamp(now - m_menuTime, 0.0, 0.1));
        in.defaultFov = ctx.settings.values().display.fov;
        m_menuTime = now;
        menu.update(in);
        menu.apply(ctx.viewport, look.camera.nearPlane, look.camera.farPlane, frame);
    } else {
        // When hitstop starts, hold the picture of that moment, and return to the current state when it ends
        const bool hitStop = ctx.feedback.hitStop();
        if (hitStop && !m_frozen) {
            m_frozenPrevious = sim().previous();
            m_frozenCurrent = sim().world().state;
            m_frozenAlpha = sim().alpha();
        }
        m_frozen = hitStop;
        const WorldState& previous = m_frozen ? m_frozenPrevious : sim().previous();
        const WorldState& current = m_frozen ? m_frozenCurrent : sim().world().state;
        pawnPositions(previous, current, m_frozen ? m_frozenAlpha : sim().alpha(), m_pawnAt, m_pawnHas);
        m_juice.update(sim().world(), m_pawnAt, m_pawnHas, static_cast<f32>(m_viewTime - m_juiceTime), m_viewTime, look.juice);
        m_juiceTime = m_viewTime;
        // Music tension: the stems come in as the nearest tagger gets close to me (survivors), or to my prey (taggers)
        const WorldState& ws = sim().world().state;
        f32 tension = 0.0f;
        const u32 me = ctx.session.localPlayer();
        if (ws.flow.phase == MatchPhase::Playing && me < ws.playerCount && m_pawnHas[me]) {
            const bool hunter = isTagger(ws.slots[me]);
            f32 best = look.juice.arrowRange * 2.0f; // const-ok: past this nothing is tense
            for (u32 i = 0; i < ws.playerCount; ++i) {
                if (i == me || !m_pawnHas[i] || (hunter ? !isSurvivor(ws.slots[i]) : !isTagger(ws.slots[i]))) continue;
                const Vec3 d = m_pawnAt[i] - m_pawnAt[me];
                best = std::min(best, std::sqrt(d.x * d.x + d.z * d.z));
            }
            tension = 1.0f - best / (look.juice.arrowRange * 2.0f); // const-ok: same range as above
        }
        ctx.audio.setGlobalParam("tension", 0.2f + 0.8f * tension);

        // The camera follows my character. While waiting to respawn it stays at the last spot
        const u32 local = ctx.session.localPlayer();
        const Pawn* mine = playerPawn(current, local);
        const bool hasTarget = mine && local < m_pawnHas.size() && m_pawnHas[local];
        const Vec3 target = hasTarget ? m_pawnAt[local] + Vec3{0.0f, m_juice.cameraDip(), 0.0f} : Vec3{};
        const Pawn* followed = mine; // the camera's wall rays skip the followed body
        const f32 dt = static_cast<f32>(std::clamp(now - m_cameraTime, 0.0, 0.1)); // first frame / stalls: no jumps
        m_cameraTime = now;
        const Vec3 shake = ctx.feedback.cameraShake(hasTarget ? target : m_camera.brain.pose().position);
        m_camera.update(sim().world(), followed, hasTarget ? &target : nullptr, hitStop ? 0.0f : dt,
                        ctx.settings.values().display.fov + m_juice.fovOffset(), shake, local < current.playerCount && current.slots[local].role == Role::Tagger, look.camera);
        m_camera.apply(ctx.viewport, look.camera, frame);
    }
    applyEnvironment(m_scene.environment, ctx.models, frame);
    applyProbes(m_scene, ctx.models, m_probes, frame);
    applyLights(m_scene, m_lights, frame);
    if (sim().started()) {
        m_juice.addLights(m_lights); // after the scene lights: the vector may grow, so point the frame at it again
        frame.lights = m_lights.data();
        frame.lightCount = static_cast<u32>(m_lights.size());
        m_juice.applyPost(frame.post, ctx.settings.values().gameplay.flashScale);
    }
    drawScene(m_scene, ctx.models, frame.cameraPos, m_viewTime, out);
    if (sim().started()) {
        const WorldState& shown = m_frozen ? m_frozenCurrent : sim().world().state;
        drawMapObjects(shown, look, m_viewTime, ctx.models, out);
        drawEffects(sim().world(), shown, ctx.session.localPlayer(), look, m_viewTime, ctx.models, out);
        drawPickups(sim().world(), shown, look, m_viewTime, ctx.models, out);
        drawWorld(sim().world(), shown, m_pawnAt, m_pawnHas, ctx.session.localPlayer(), look, m_juice, m_chars, m_viewTime, ctx.models, out);
        for (const auto& [row, at] : m_chars.events) ctx.feedback.play(row, at); // footsteps from the animation table
    }
}

// F1: round state and cheats (sent as confirmed commands, so every peer applies them on the same tick)
void GameSession::debugUi(game::GameContext& ctx) {
#if MEALKIT_DEBUG_UI
    if (!sim().started()) return;
    const World& world = sim().world();
    const WorldState& s = world.state;
    ImGui::SetNextWindowPos(ImVec2(ctx.viewport.x + 10.0f, ctx.viewport.y + 200.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("FuseTag", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        const u32 left = s.matchEnd > s.tick ? (s.matchEnd - s.tick) / world.tickRate : 0u;
        ImGui::Text("tick %u | phase %u | left %us%s | hits %u downs %u swaps %u heals %u | escaped %u kicks %u fails %u", s.tick,
                    static_cast<u32>(s.flow.phase), left, s.endgame ? " (endgame)" : "", s.hits, s.downs, s.swaps, s.heals, s.escapedCount,
                    s.kicks, s.skillFails);
        auto cheat = [&](CheatKind kind, u32 slot) {
            DebugCheat d;
            d.kind = kind;
            d.slot = slot;
            sim::sendCommand(ctx.session, d);
        };
        static const char* kRole[] = {"surv", "TAGR", "esc "};
        static const char* kHealth[] = {"healthy", "hurt   ", "DOWN   "};
        for (u32 i = 0; i < s.playerCount; ++i) {
            const PlayerSlot& p = s.slots[i];
            ImGui::PushID(static_cast<int>(i));
            const Pawn* pawn = playerPawn(s, i);
            ImGui::Text("%u%s %s %s rec %4.1fs set %u herbs %02x stir %4.1fs hits %u swaps %u", i + 1, p.bot ? " bot" : "    ",
                        kRole[static_cast<u32>(p.role) % 3], p.role == Role::Survivor ? kHealth[static_cast<u32>(p.health) % 3] : "       ",
                        static_cast<f32>(p.recover) / static_cast<f32>(world.tickRate), p.setId, p.herbs,
                        static_cast<f32>(p.stir) / static_cast<f32>(world.tickRate), p.hits, p.swaps);
            ImGui::SameLine();
            if (ImGui::SmallButton("tagger")) cheat(CheatKind::MakeTagger, i);
            ImGui::SameLine();
            if (ImGui::SmallButton("hit")) cheat(CheatKind::Hit, i);
            ImGui::SameLine();
            if (ImGui::SmallButton("down")) cheat(CheatKind::Down, i);
            ImGui::SameLine();
            if (ImGui::SmallButton("heal")) cheat(CheatKind::Recover, i);
            ImGui::SameLine();
            if (ImGui::SmallButton("herbs")) cheat(CheatKind::GiveHerbs, i);
            ImGui::SameLine();
            if (ImGui::SmallButton("escape")) cheat(CheatKind::Escape, i);
            if (pawn && botDriven(world, i)) { // bot debug: task, its target, the goal and the path left
                ImGui::SameLine();
                ImGui::TextDisabled("%s %s -> %.0f %.0f (%u/%u pts)", reflect::enumName(p.botTask).c_str(),
                                    p.botTarget == kNoSlot ? "-" : std::to_string(p.botTarget).c_str(), p.botGoal.x, p.botGoal.z,
                                    p.botPathNext, p.botPathCount);
            }
            ImGui::PopID();
        }
        if (ImGui::Button(world.tuning.navDebug ? "Hide bot paths" : "Show bot paths")) cheat(CheatKind::ToggleNavDebug, 0);
    }
    ImGui::End();
#else
    (void)ctx;
#endif
}

} // namespace fusetag
