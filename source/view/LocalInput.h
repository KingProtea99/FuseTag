#pragma once

#include "sim/World.h"
#include "view/Camera.h"

#include "mealkit/input/Actions.h"

// Local controls (input actions move/run/runToggle/crouch/primary/secondary/fast/activePerk, assets/input.bindings) → GameInput (8 bytes).
// The move direction is computed relative to the camera and quantized as a world direction, and the camera's flat forward is the aim
// (outside the simulation, so trig is fine). The buttons are sent as they are: what a button means for a survivor or a tagger is
// decided in sim/ (sim/World.h "Buttons held"), so a role swap can't cross inputs. Run is a hold, or a toggle with the runToggle key.
namespace fusetag {

struct LocalInput {
    bool running = false; // toggled by runToggle
    bool primaryLatch = false, secondaryLatch = false, fastLatch = false, perkLatch = false;
    // Stirring (docs/IMPROVEMENTS_2026-12-09c/06_CAULDRON.md 2): the mouse moves a ladle on the 2D stage; its turn about the cauldron's
    // middle is summed (degrees, + = clockwise on screen) until the next tick takes it
    static constexpr mealkit::f32 kStirRadius = 190.0f; // the liquid's radius on the stage (hud.ui cauldron stage, 1080p units)
    mealkit::f32 stirAngle = 0.0f;
    mealkit::Vec2 stirCursor{0.0f, 120.0f}; // the ladle, from the middle (y up)
    mealkit::Vec2 stirStep{};        // mouse motion gathered until it is long enough to have a direction
    mealkit::f32 stirLastHeading = 0.0f; // direction of the last such step (radians)
    bool stirHasLast = false;
    mealkit::f32 stirTravel = 0.0f; // degrees turned in all (view only: bubbles on the stage), never cleared by a tick

    // Every frame: toggles run and remembers buttons briefly pressed between ticks until the next tick
    void poll(const mealkit::input::Actions& actions) {
        pollStir(actions.axis2("look"));
        if (actions.pressed("runToggle")) running = !running;
        primaryLatch |= actions.pressed("primary");
        secondaryLatch |= actions.pressed("secondary");
        fastLatch |= actions.pressed("fast");
        perkLatch |= actions.pressed("activePerk");
    }
    // Every tick: turns the current controls into input. Call clearLatches() after
    GameInput sample(const mealkit::input::Actions& actions, const GameCamera& camera) const;
    void clearLatches() {
        primaryLatch = secondaryLatch = fastLatch = perkLatch = false;
        stirAngle = 0.0f;
    }
    void pollStir(mealkit::Vec2 move); // look is in pixels, up is +
};

} // namespace fusetag
