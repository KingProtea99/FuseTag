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

    // Every frame: toggles run and remembers buttons briefly pressed between ticks until the next tick
    void poll(const mealkit::input::Actions& actions) {
        if (actions.pressed("runToggle")) running = !running;
        primaryLatch |= actions.pressed("primary");
        secondaryLatch |= actions.pressed("secondary");
        fastLatch |= actions.pressed("fast");
        perkLatch |= actions.pressed("activePerk");
    }
    // Every tick: turns the current controls into input. Call clearLatches() after
    GameInput sample(const mealkit::input::Actions& actions, const GameCamera& camera) const;
    void clearLatches() { primaryLatch = secondaryLatch = fastLatch = perkLatch = false; }
};

} // namespace fusetag
