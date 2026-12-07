#pragma once

#include "sim/World.h"
#include "view/Camera.h"

#include "mealkit/input/Actions.h"

// Local controls (input actions move/walk/crouch/interact/attack/ability/skill, assets/input.bindings) → GameInput (8 bytes).
// The move direction is computed relative to the camera and quantized as a world direction, and the camera's flat forward is the aim
// (outside the simulation, so trig is fine). Walk is a toggle kept here; the input carries its current state.
namespace fusetag {

struct LocalInput {
    bool walking = false;
    bool attackLatch = false, skillLatch = false, abilityLatch = false;

    // Every frame: toggles walk and remembers buttons briefly pressed between ticks until the next tick
    void poll(const mealkit::input::Actions& actions) {
        if (actions.pressed("walk")) walking = !walking;
        attackLatch |= actions.pressed("attack");
        skillLatch |= actions.pressed("skill");
        abilityLatch |= actions.pressed("ability");
    }
    // Every tick: turns the current controls into input. Call clearLatches() after
    GameInput sample(const mealkit::input::Actions& actions, const GameCamera& camera) const;
    void clearLatches() { attackLatch = skillLatch = abilityLatch = false; }
};

} // namespace fusetag
