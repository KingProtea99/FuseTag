#include "app/GameSession.h"
#include "app/Headless.h"
#include "sim/Commands.h"
#include "view/Vfx.h"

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

// The cabinet my survivor hides in, nullptr if none (the camera looks out of its door)
const CabinetSpot* hidingIn(const WorldState& state, u32 local) {
    if (local >= state.playerCount) return nullptr;
    const u32 c = state.slots[local].cabinet;
    return c < state.cabinetCount ? &state.cabinets[c] : nullptr;
}

// Lobby choice = character set, in tables/sets.table row order (strings "set.<id>"); the perks are chosen beside it (ui/lobby.ui)
constexpr const char* kSetKeys[] = {"set.flame", "set.frost", "set.shadow", "set.vine", "set.wind", "set.mirror", "set.bell", "set.book"};
constexpr const char* kSetPortraits[] = {"flame", "frost", "shadow", "bandage", "wind", "mirror", "bell", "book"}; // ui/portraits/<x>_<role>.png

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
    ctx.audio.playMusic("explore"); // assets/sounds.events: the calm track; "chase" takes over during chases (update)
    m_chaseMusic = false;
    m_chaseSeenAt = -1.0;
    if (!ctx.ui.isOpen(m_hud)) m_hud = ctx.ui.open("ui/hud.ui");
    ctx.ui.bind(m_hud, m_hudVm);
}

// Match end (back to lobby, left, disconnected): discard the World and close match screens
void GameSession::stop(game::GameContext& ctx) {
    sim().stop();
    ctx.audio.stopMusic(1.0f);
    if (m_hud) ctx.ui.close(m_hud);
    m_hud = 0;
    if (m_missionScreen) ctx.ui.close(m_missionScreen);
    m_missionScreen = 0;
    m_mission.stop();
    m_flow.stop(ctx);
    game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
}

// Herb missions (docs/IMPROVEMENTS_2026-12-09b.md 4.1): the window opens when the simulation puts me on a source's mission and stays
// a moment after the result to show it. The result goes out as a HerbMission command, not before herbMissionMin (the simulation
// ignores an early one), and again every half second while the simulation still has me on that mission.
void GameSession::updateMission(game::GameContext& ctx, bool mouseFree, f32 dt) {
    static const char* kScreens[kMissionKinds] = {"ui/herb_moonpetal.ui", "ui/herb_embermoss.ui", "ui/herb_frostroot.ui",
                                                  "ui/herb_starcap.ui",   "ui/herb_mandrake.ui",  "ui/herb_wispbloom.ui"};
    const World& world = sim().world();
    const WorldState& s = world.state;
    const u32 me = ctx.session.localPlayer();
    const MissionTuning& t = ctx.viewTuning<ViewTuning>().mission;
    const bool on = me < s.playerCount && s.slots[me].action == Action::Gather && s.slots[me].actionTarget < s.herbSpotCount &&
                    !botDriven(world, me) && !m_options.bot;
    const u32 source = on ? s.slots[me].actionTarget : kNoSlot;
    if (on && (!m_mission.active() || m_mission.source() != source)) {
        if (m_missionScreen) ctx.ui.close(m_missionScreen);
        m_mission.start(s.herbSpots[source].herb, source, s.tick * 31u + me, t); // const-ok: any mix of tick and seat
        m_missionScreen = ctx.ui.open(kScreens[m_mission.herb()]);
        m_missionSentAt = -1.0;
    }
    if (!m_mission.active()) return;
    const bool showingResult = m_mission.result() != MissionGame::Result::None && m_mission.resultAge() < t.resultSeconds;
    if (!on && !showingResult) {
        if (m_missionScreen) ctx.ui.close(m_missionScreen);
        m_missionScreen = 0;
        m_mission.stop();
        return;
    }
    // The mission cursor is the free OS pointer (GameCamera::freeCursor), read in board units of the mission screen
    Vec2 pointer;
    if (mouseFree) pointer = ctx.ui.screenToBoard(m_missionScreen, ctx.window.input().mouseX(), ctx.window.input().mouseY());
    const bool down = mouseFree && ctx.actions.down("primary");
    const bool pressed = mouseFree && ctx.actions.pressed("primary");
    m_mission.update(dt, mouseFree ? &pointer : nullptr, down, pressed, t);
    ctx.ui.bind(m_missionScreen, m_mission.vm);
    if (!on || m_mission.result() == MissionGame::Result::None) return;
    const bool success = m_mission.result() == MissionGame::Result::Success;
    const f32 minSeconds = static_cast<f32>(world.tuning.herbMissionMin.value) / static_cast<f32>(std::max(world.tickRate, 1u));
    if (success && m_mission.elapsed() < minSeconds + 0.1f) return; // const-ok: a little margin for the tick the command lands on
    if (m_missionSentAt >= 0.0 && m_viewTime - m_missionSentAt < 0.5) return; // const-ok: resend interval
    HerbMission command;
    command.source = source;
    command.success = success;
    sim::sendCommand(ctx.session, command);
    m_missionSentAt = m_viewTime;
}

void GameSession::update(game::GameContext& ctx, f64 dt) {
    session::Session& session = ctx.session;
    const ViewTuning& look = ctx.viewTuning<ViewTuning>();
    loadSave(ctx.userFolder);
    // Screen flow: opens screens matching the session phase and handles buttons (menu/lobby/pause/results/chat)
    FlowGame flow;
    flow.resultsSeconds = look.resultsSeconds;
    flow.chatShowSeconds = look.chatShowSeconds;
    flow.choices = kSetKeys;
    loadPerks();
    flow.perkDesc[0] = perkDescription(ctx.strings, m_perks, perkRow(m_perks, PerkSlot::Tagger, m_save.perkTagger));
    flow.perkDesc[1] = perkDescription(ctx.strings, m_perks, perkRow(m_perks, PerkSlot::Mobility, m_save.perkMobility));
    flow.perkDesc[2] = perkDescription(ctx.strings, m_perks, perkRow(m_perks, PerkSlot::Wildcard, m_save.perkWildcard));
    flow.memberChoice = memberSet;
    flow.choicePortraits = kSetPortraits;
    flow.choiceForms = kSetKeys;
    for (u32 k = 0; k < 3; ++k) { // const-ok: tagger, mobility, wildcard
        const PerkSlot kind = k == 0 ? PerkSlot::Tagger : k == 1 ? PerkSlot::Mobility : PerkSlot::Wildcard;
        u32 n = 0;
        for (u32 i = 0; i < m_perks.size() && n < 4; ++i) { // const-ok: four perks of each kind
            if (m_perks[i].slot != kind) continue;
            flow.perkIcons[k][n] = "ui/icons/perk_" + m_perks.ids[i] + ".png";
            flow.perkNames[k][n] = ctx.strings.get("perk." + m_perks.ids[i]);
            ++n;
        }
    }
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
        // Stirring and herb missions take the mouse: the camera holds still
        m_camera.lockLook = (me < now.playerCount && (now.slots[me].action == Action::Stir || now.slots[me].action == Action::Gather)) ||
                            m_hudVm.bigMap; // the big map holds the view still (moving still works)
        m_camera.freeCursor = m_mission.active() && m_mission.result() == MissionGame::Result::None;
        const bool captured = m_camera.control(ctx.window, ctx.actions, look.camera);
        if (captured) m_input.poll(ctx.actions);
        updateMission(ctx, captured, static_cast<f32>(dt));
        if (ctx.actions.pressed("menu.settings")) ctx.settings.open(); // standard settings screen
    } else {
        m_camera.release(ctx.window, ctx.actions);
        updateMission(ctx, false, static_cast<f32>(dt));
    }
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
            // rows match only "player": the other side of a swap or a hit gets its own reaction
            if (e.kind == EventKind::Swap && e.other == local) ctx.feedback.play("SwapNewTagger", e.position);
            if (e.kind == EventKind::PerkUsed && e.player == local && static_cast<u32>(e.value) == static_cast<u32>(PerkEffect::Premonition))
                m_hudView.edgeFlash = 1.0f; // Premonition: a tagger is looking my way
            if (e.kind == EventKind::Push && e.other == local) ctx.feedback.play("HitVictim", e.position);
            if (e.kind == EventKind::Hit && e.other == local) ctx.feedback.play("HitVictim", e.position);
            if (e.kind == EventKind::VineHit && e.other == local) ctx.feedback.play("VineRooted", e.position);
            m_juice.onEvent(e, world, local, m_viewTime);
        }
    };
    if (!m_flow.pausesSimulation()) sim().update(session, dt, sample, onTick); // pause in solo play halts the match
    fillHud(sim().world(), session.localPlayer(), m_names, ctx.strings, ctx.actions, look, static_cast<f32>(std::clamp(m_viewTime - m_hudTime, 0.0, 0.1)), m_hudView, m_hudVm);
    { // the 2D stirring stage (docs/IMPROVEMENTS_2026-12-09c/06_CAULDRON.md 3): the ladle where the mouse moved it, the liquid clearing up
        const JuiceTuning& j = look.juice;
        m_hudVm.stage = m_hudVm.stirring;
        if (m_hudVm.stage) {
            constexpr f32 kStage = 560.0f, kLadle = 160.0f, kHint = 96.0f, kHintCircle = 120.0f; // const-ok: hud.ui stage sizes
            m_hudVm.ladleX = kStage * 0.5f + m_input.stirCursor.x - kLadle * 0.5f;
            m_hudVm.ladleY = kStage * 0.5f - m_input.stirCursor.y - kLadle * 0.5f;
            const f32 k = std::clamp(m_hudVm.stir, 0.0f, 1.0f);
            u32 mixed = 0;
            for (u32 shift = 0; shift < 32; shift += 8) { // const-ok: RGBA8 channels
                const f32 a0 = static_cast<f32>((j.liquidStart.value >> shift) & 0xFFu), b0 = static_cast<f32>((j.liquidEnd.value >> shift) & 0xFFu);
                mixed |= static_cast<u32>(std::lround(a0 + (b0 - a0) * k)) << shift;
            }
            m_hudVm.liquidColor.value = mixed;
            m_hudVm.stageHint = k < j.stageHintUntil;
            const f32 turn = static_cast<f32>(m_viewTime) * j.stageHintSpeed * (m_hudVm.stirCcw ? -1.0f : 1.0f); // screen y is down: + = clockwise
            m_hudVm.hintX = kStage * 0.5f + std::cos(turn) * kHintCircle - kHint * 0.5f;
            m_hudVm.hintY = kStage * 0.5f + std::sin(turn) * kHintCircle - kHint * 0.5f;
            // bubbles: one per bubbleEvery degrees stirred, from the ladle's spot in the liquid, rising and fading
            constexpr f32 kBubble = 40.0f; // const-ok: hud.ui bubble image size
            if (m_input.stirTravel - m_bubbleTravel > j.bubbleEvery * 4.0f) m_bubbleTravel = m_input.stirTravel - j.bubbleEvery; // const-ok: catch up after a pause
            while (j.bubbleEvery > 0.0f && m_input.stirTravel - m_bubbleTravel >= j.bubbleEvery) {
                m_bubbleTravel += j.bubbleEvery;
                m_bubbleSeed = m_bubbleSeed * 1664525u + 1013904223u; // const-ok: LCG (view-only jitter)
                const f32 jitter = static_cast<f32>((m_bubbleSeed >> 8) & 0xFFFFu) / 65535.0f - 0.5f; // const-ok: 16-bit to -0.5..0.5
                StageBubble& b = m_bubbles[m_bubbleNext++ % 24]; // const-ok: m_bubbles size
                b.at = {kStage * 0.5f + m_input.stirCursor.x * 0.8f + jitter * 60.0f, kStage * 0.5f - m_input.stirCursor.y * 0.8f}; // const-ok: inside the rim, spread
                b.born = m_viewTime;
            }
            m_hudVm.bubblesCount = 0;
            for (const StageBubble& b : m_bubbles) {
                const f32 age = static_cast<f32>(m_viewTime - b.born) / std::max(j.bubbleLife, 0.05f); // const-ok: guard
                if (age < 0.0f || age >= 1.0f || m_hudVm.bubblesCount >= m_hudVm.bubbles.size()) continue;
                BubbleVm& v = m_hudVm.bubbles[m_hudVm.bubblesCount++];
                v.x = b.at.x - kBubble * 0.5f + std::sin(age * 9.0f + b.at.x) * 6.0f; // const-ok: wobble
                v.y = b.at.y - kBubble * 0.5f - age * j.bubbleRise;
                v.opacity = 1.0f - age * age;
                v.scale = j.bubbleSize * (0.6f + 0.5f * k) * (0.7f + 0.6f * age); // const-ok: grows as it rises and with progress
                v.color = m_hudVm.liquidColor;
            }
        }
    }
    { // the cabinet door's slats stay on the door while the look turns inside (docs: cabinet view)
        const f32 halfFov = std::max(ctx.settings.values().display.fov, 10.0f) * 0.5f * (3.14159265f / 180.0f); // const-ok: degrees to radians
        const f32 k = 540.0f / std::tan(halfFov); // const-ok: half the 1080p board height
        m_hudVm.slatsX = -std::tan(m_camera.peek.x) * k;
        m_hudVm.slatsY = -std::tan(m_camera.peek.y) * k;
    }
    m_hudTime = m_viewTime;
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
            f32 best = look.juice.tensionRange; // past this nothing is tense
            for (u32 i = 0; i < ws.playerCount; ++i) {
                if (i == me || !m_pawnHas[i] || (hunter ? !isSurvivor(ws.slots[i]) : !isTagger(ws.slots[i]))) continue;
                const Vec3 d = m_pawnAt[i] - m_pawnAt[me];
                best = std::min(best, std::sqrt(d.x * d.x + d.z * d.z));
            }
            tension = 1.0f - best / std::max(look.juice.tensionRange, 0.01f); // const-ok: no divide by zero
        }
        // Chase music (like DbD): the calm track crossfades into the chase track the moment a chase starts (I'm chased, or as the
        // tagger I'm chasing someone: sim chasedBy) and back once it has been over for chaseMusicHold seconds
        bool chase = false;
        if (ws.flow.phase == MatchPhase::Playing && me < ws.playerCount) {
            if (isTagger(ws.slots[me])) {
                for (u32 i = 0; i < ws.playerCount && !chase; ++i) chase = ws.slots[i].chasedBy == me;
            } else chase = ws.slots[me].chasedBy != kNoSlot;
        }
        if (chase) m_chaseSeenAt = m_viewTime;
        const bool chaseMusic = m_chaseSeenAt >= 0.0 && m_viewTime - m_chaseSeenAt < look.juice.chaseMusicHold;
        if (chaseMusic != m_chaseMusic) {
            m_chaseMusic = chaseMusic;
            ctx.audio.playMusic(chaseMusic ? "chase" : "explore"); // sounds.events: each track's transition and crossfade
        }
        ctx.audio.setGlobalParam("tension", chaseMusic ? 0.5f + 0.5f * tension : 0.2f + 0.8f * tension); // const-ok: the chase keeps its drums

        // The camera follows my character. While waiting to respawn it stays at the last spot
        const u32 local = ctx.session.localPlayer();
        const Pawn* mine = playerPawn(current, local);
        const bool hasTarget = mine && local < m_pawnHas.size() && m_pawnHas[local];
        const Vec3 target = hasTarget ? m_pawnAt[local] + Vec3{0.0f, m_juice.cameraDip(), 0.0f} : Vec3{};
        const Pawn* followed = mine; // the camera's wall rays skip the followed body
        const f32 dt = static_cast<f32>(std::clamp(now - m_cameraTime, 0.0, 0.1)); // first frame / stalls: no jumps
        m_cameraTime = now;
        const Vec3 shake = ctx.feedback.cameraShake(hasTarget ? target : m_camera.brain.pose().position);
        { // stirring: the camera rises above the cauldron
            const bool stirring = mine && current.slots[local].action == Action::Stir && current.slots[local].actionTarget < current.cauldronCount;
            m_camera.topOn = stirring;
            if (stirring) m_camera.topCenter = current.cauldrons[current.slots[local].actionTarget].position;
        }
        m_camera.update(sim().world(), followed, hasTarget ? &target : nullptr, hitStop ? 0.0f : dt,
                        ctx.settings.values().display.fov + m_juice.fovOffset(), shake, local < current.playerCount && current.slots[local].role == Role::Tagger,
                        hidingIn(current, local), look.camera);
        m_camera.apply(ctx.viewport, look.camera, frame);
    }
    if (sim().started()) fillWorldMarks(sim().world(), ctx.session.localPlayer(), frame.viewProj, m_hudVm);
    applyEnvironment(m_scene.environment, ctx.models, frame);
    applyProbes(m_scene, ctx.models, m_probes, frame);
    applyLights(m_scene, m_lights, frame);
    if (sim().started()) {
        m_juice.addLights(m_lights); // after the scene lights: the vector may grow, so point the frame at it again
        if (look.juice.fillRange > 0.0f) {
            render::PointLight fill;
            fill.position = frame.cameraPos + Vec3{0.0f, look.juice.fillHeight, 0.0f};
            fill.range = look.juice.fillRange;
            fill.color = look.juice.fillColor;
            m_lights.push_back(fill);
        }
        frame.lights = m_lights.data();
        frame.lightCount = static_cast<u32>(m_lights.size());
        m_juice.applyPost(frame.post, ctx.settings.values().gameplay.flashScale);
    }
    drawScene(m_scene, ctx.models, frame.cameraPos, m_viewTime, out);
    if (sim().started()) {
        const WorldState& shown = m_frozen ? m_frozenCurrent : sim().world().state;
        for (u32 i = 0; i < kMaxBarriers; ++i) { // the barrier rise animation starts the frame a barrier is first seen up
            const bool up = i < shown.barrierCount && shown.barriers[i].state == BarrierState::Raised;
            if (up && !m_barrierWasUp[i]) m_barrierUpAt[i] = m_viewTime;
            m_barrierWasUp[i] = up;
            m_barrierRise[i] = up ? static_cast<f32>(m_viewTime - m_barrierUpAt[i]) / std::max(look.juice.barrierRiseTime, 0.01f) : 1.0f; // const-ok: guard
        }
        drawMapObjects(shown, look, m_viewTime, m_barrierRise, ctx.models, frame.cameraPos, out);
        drawEffects(sim().world(), shown, ctx.session.localPlayer(), look, m_viewTime, ctx.models, out);
        drawPickups(sim().world(), shown, ctx.session.localPlayer(), look, m_viewTime, ctx.models, frame.cameraPos, out);
        m_chars.previous = m_frozen ? &m_frozenPrevious : &sim().previous();
        m_chars.alpha = m_frozen ? m_frozenAlpha : sim().alpha();
        drawWorld(sim().world(), shown, m_pawnAt, m_pawnHas, look, m_juice, m_chars, m_viewTime, ctx.models, frame.cameraPos, out);
        if (!m_sprites) m_sprites = std::make_unique<render::SpriteTextures>(ctx.renderer);
        drawVfx(sim().world(), shown, m_pawnAt, m_pawnHas, ctx.session.localPlayer(), look, m_juice, m_viewTime, *m_sprites, frame.cameraPos, out);
        if (!hidingIn(shown, ctx.session.localPlayer())) // the 'screen flashes' setting also turns the streaks off
            drawSpeedStreaks(m_juice.speedK() * ctx.settings.values().gameplay.flashScale, m_viewTime, frame.cameraPos, frame.cameraForward, look.juice, *m_sprites, out);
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
