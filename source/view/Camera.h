#pragma once

#include "sim/World.h"
#include "view/ViewTuning.h"

#include "mealkit/camera/Brain.h"
#include "mealkit/input/Actions.h"
#include "mealkit/platform/Window.h"
#include "mealkit/render/Renderer.h"

// Game camera: the engine camera brain (mealkit/camera/Brain.h) over the scene's virtual cameras, with the player's look/zoom input.
// Without virtual cameras in the scene, CameraTuning::fallback (third-person spring arm) follows my character. Unrelated to the simulation.
namespace fusetag {

struct GameCamera {
    mealkit::camera::Brain brain;
    bool orbiting = false;
    bool waitingClick = false; // window focus came back: the cursor is free until the first click
    bool swallowing = false;  // that click is still held: not passed on to the controls
    bool freeCursor = false;  // herb mission: the OS pointer is free (visible, not held at the center) and is the mission cursor
    bool lockLook = false;    // stirring: the mouse circles the ladle, the camera holds still
    mealkit::Vec2 look;
    mealkit::f32 zoom = 0.0f;
    mealkit::f32 profile = 0.0f; // 0 = survivor camera, 1 = tagger camera (moves toward the role's value over profileBlend)
    // Inside a cabinet: a first person look out of its door that blends in over cabinetBlend (the spring arm would press into the cabinet's walls)
    mealkit::f32 hide = 0.0f;        // 0 = third person, 1 = cabinet view
    mealkit::Vec2 peek;              // look offset inside the cabinet (radians: yaw, pitch), held within the cabinet limits
    mealkit::Vec3 hideEye, hideFront{0.0f, 0.0f, 1.0f}; // the last cabinet's eye and door direction (kept while blending out)
    // Stirring: a view from above the cauldron that blends in over topBlend (docs/IMPROVEMENTS_2026-12-09c/06_CAULDRON.md 1)
    bool topOn = false;             // set before update: I stir topCenter's cauldron
    mealkit::Vec3 topCenter;        // kept while blending out
    mealkit::f32 top = 0.0f;        // 0 = third person, 1 = top view

    void load(const mealkit::scene::Scene& flat, const CameraTuning& tuning);
    // Every frame: actions orbit (rotate with look while held), turn (rotate immediately, pad), zoom (zoom amount)
    // Returns whether the controls (buttons) may be read this frame: false while the mouse is free or its capturing click is held
    bool control(mealkit::Window& window, const mealkit::input::Actions& actions, const CameraTuning& tuning);
    void release(mealkit::Window& window, const mealkit::input::Actions& actions); // menus open: no turning
    // Moves the brain. target = my character or the one I spectate (nullptr while waiting to respawn), followed = its body (the spring arm
    // wall rays skip it), world for those rays, shake from the feedback table
    // tagger: my role (blends the tagger camera profile in). The follow point moves to the camera's right by shoulderOffset
    // cabinet: the cabinet I hide in (nullptr when not hidden)
    void update(const World& world, const Pawn* followed, const mealkit::Vec3* target, mealkit::f32 dt, mealkit::f32 fov, mealkit::Vec3 shake,
                bool tagger, const CabinetSpot* cabinet, const CameraTuning& tuning);
    void apply(mealkit::render::Viewport viewport, const CameraTuning& tuning, mealkit::render::FrameParams& frame) const;
    mealkit::Vec3 forward() const { return brain.flatForward(); } // horizontal forward (move input → world direction)
};

} // namespace fusetag
