#pragma once

#include "app/Flow.h"
#include "app/ProjectSettings.h"
#include "app/SaveData.h"
#include "sim/World.h"
#include "view/Camera.h"
#include "view/Draw.h"
#include "view/Hud.h"
#include "view/HerbMission.h"
#include "view/LocalInput.h"
#include "view/ViewTuning.h"

#include "mealkit/game/SimulationGame.h"
#include "mealkit/render/DrawList.h"
#include "mealkit/render/Renderer.h"
#include "mealkit/render/Sprites.h"
#include "mealkit/scene/Scene.h"

#include <memory>
#include <string>
#include <vector>

// Running one match: runs the simulation (sim/) every confirmed tick, sends local input, and draws the view (view/).
// The shipping game (main.cpp) uses this class directly, and the general-purpose editor uses it through the game DLL (GameModule.cpp).
namespace fusetag {

class GameSession final : public mealkit::game::SimulationGame<World> {
public:
    using ProjectSettingsType = ProjectSettings; // game items in the editor [Project Settings] window
    using ViewTuningType = ViewTuning;           // assets/view.tuning, "View" tab of the [Tuning] panel
    using EventType = GameEvent;                 // tick events ([Feedback] panel, assets/feedback.table)

    GameSession() = default;
    GameSession(const GameSession&) = delete;
    GameSession& operator=(const GameSession&) = delete;

    void start(mealkit::game::GameContext& ctx, const mealkit::scene::Scene& scene,
               const mealkit::game::PlayOptions& options) override;
    void stop(mealkit::game::GameContext& ctx) override;
    bool menus() const override { return true; } // title/menu/lobby/results screens (app/Flow.cpp)
    void update(mealkit::game::GameContext& ctx, mealkit::f64 dt) override;
    void buildFrame(mealkit::game::GameContext& ctx, mealkit::f64 now, mealkit::render::FrameParams& frame,
                    mealkit::render::DrawList& out) override;
    void debugUi(mealkit::game::GameContext& ctx) override;
    void lobby(mealkit::session::Session& session, const mealkit::game::PlayOptions& options,
               const std::string& userFolder) override;

private:
    void loadSave(const std::string& userFolder);
    void loadPerks(); // tables/perks.table for the loadout screen (rows of each kind, descriptions)

    Flow m_flow;                                          // screen flow (menu, lobby, pause, results)
    mealkit::scene::Scene m_scene;                        // the flattened match scene (also drawn behind menus)
    const mealkit::scene::Scene* m_sceneSource = nullptr; // the source m_scene was made from
    mealkit::game::PlayOptions m_options;
    GameCamera m_camera;     // the match: virtual cameras of the scene, or following my character
    GameCamera m_menuCamera; // behind the menu/lobby
    LocalInput m_input;
    std::vector<mealkit::render::ReflectionProbe> m_probes; // filled every frame
    std::unique_ptr<mealkit::render::SpriteTextures> m_sprites; // rune and star pictures of the effects (view/Vfx.cpp), made on first use
    std::vector<mealkit::render::PointLight> m_lights;      // filled every frame
    mealkit::f64 m_cameraTime = 0.0, m_menuTime = 0.0;      // last buildFrame times (camera dt)
    mealkit::f64 m_viewTime = 0.0;                          // clock for view animation (sum of update dt, stops in hitstop)
    mealkit::f64 m_juiceTime = 0.0;                         // m_viewTime at the last juice update
    Juice m_juice;
    CharacterView m_chars; // skinned characters: animation state per player                                          // squash and stretch, bomb, lights, screen kicks (view/Juice.h)
    WorldState m_frozenPrevious, m_frozenCurrent;           // the picture held during hitstop
    mealkit::f32 m_frozenAlpha = 0.0f;
    bool m_frozen = false;
    std::array<mealkit::Vec3, mealkit::session::kMaxPlayers> m_pawnAt{}; // interpolated character centers this frame
    std::array<bool, mealkit::session::kMaxPlayers> m_pawnHas{};
    mealkit::u32 m_hud = 0;
    HudVm m_hudVm;
    // Herb mission window (view/HerbMission.h): open while the simulation keeps me on Action::Gather
    MissionGame m_mission;
    mealkit::u32 m_missionScreen = 0;
    mealkit::f64 m_missionSentAt = -1.0; // view time the result went out (resent if the simulation hasn't taken it)
    void updateMission(mealkit::game::GameContext& ctx, bool mouseFree, mealkit::f32 dt);
    HudViewState m_hudView;  // minimap fades between frames (view only)
    f64 m_hudTime = 0.0;
    bool m_chaseMusic = false; // the chase track plays (else the calm one)
    f64 m_chaseSeenAt = -1.0;  // view time a chase was last seen (the music holds a while after it)
    struct StageBubble { mealkit::Vec2 at{}; f64 born = -100.0; };
    StageBubble m_bubbles[24]; // the stirring stage's rising bubbles (view only)
    u32 m_bubbleNext = 0;
    f32 m_bubbleTravel = 0.0f; // m_input.stirTravel when the last bubble rose
    u32 m_bubbleSeed = 1;
    f64 m_barrierUpAt[kMaxBarriers] = {}; // view time each barrier was first seen raised (rise animation)
    bool m_barrierWasUp[kMaxBarriers] = {};
    f32 m_barrierRise[kMaxBarriers] = {};
    SaveData m_save; // saves/progress.save
    bool m_saveLoaded = false;
    mealkit::sim::Table<PerkKind> m_perks; // the loadout screen reads the perk rows (the match reads its own copy)
    bool m_perksLoaded = false;
    SeatNames m_names;     // player names this frame (the top bar names people)
};

} // namespace fusetag
