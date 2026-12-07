#include "view/LocalInput.h"

#include <algorithm>
#include <cmath>

using namespace mealkit;

namespace fusetag {
namespace {

i8 quantize(f32 v) { return static_cast<i8>(std::lround(std::clamp(v, -1.0f, 1.0f) * 127.0f)); }

} // namespace

GameInput LocalInput::sample(const input::Actions& actions, const GameCamera& camera) const {
    GameInput g;
    const Vec3 forward = camera.forward();
    const Vec3 right = cross(Vec3{0, 1, 0}, forward);
    const Vec2 stick = actions.axis2("move"); // length at most 1 (1 for keys, as far as tilted for sticks)
    const f32 amount = std::min(length(stick), 1.0f);
    const Vec3 move = normalize(forward * stick.y + right * stick.x) * amount;
    g.moveX = quantize(move.x);
    g.moveZ = quantize(move.z);
    const Vec3 aim = normalize(Vec3{forward.x, 0.0f, forward.z});
    g.aimX = quantize(aim.x);
    g.aimZ = quantize(aim.z);
    if (walking) g.buttons |= kButtonWalk;
    if (actions.down("crouch")) g.buttons |= kButtonCrouch;
    if (actions.down("interact")) g.buttons |= kButtonInteract;
    if (attackLatch || actions.down("attack")) g.buttons |= kButtonAttack;
    if (abilityLatch || actions.down("ability")) g.buttons |= kButtonAbility;
    if (skillLatch) g.buttons |= kButtonSkill; // a press, not held
    return g;
}

} // namespace fusetag
