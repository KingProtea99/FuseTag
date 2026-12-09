#include "view/LocalInput.h"

#include <algorithm>
#include <cmath>

using namespace mealkit;

namespace fusetag {
namespace {

i8 quantize(f32 v) { return static_cast<i8>(std::lround(std::clamp(v, -1.0f, 1.0f) * 127.0f)); }

} // namespace

void LocalInput::pollStir(Vec2 move) {
    // The ladle moves on the stage (docs/IMPROVEMENTS_2026-12-09c/06_CAULDRON.md 2): mouse pixels move it, held inside the liquid's radius.
    // The turn is measured from the mouse motion itself, not from the ladle's angle about the middle: circling turns the motion's direction a
    // full turn per circle wherever the circle is, so a ladle pressed against the rim (the hand went past it) or a circle off the middle
    // still stirs. Each step of at least kStirStep pixels gives a direction; a direction change past kStirFlip is a back-and-forth shake
    // (or a stop and restart), not circling, and doesn't count
    stirCursor = stirCursor + Vec2{move.x, move.y};
    const f32 r = length(stirCursor);
    if (r > kStirRadius) stirCursor = stirCursor * (kStirRadius / r);
    constexpr f32 kStirStep = 6.0f;            // const-ok: pixels of motion for one direction sample
    constexpr f32 kStirFlip = 100.0f * 0.0174533f; // const-ok: 100 degrees in radians
    stirStep = stirStep + Vec2{move.x, move.y};
    if (length(stirStep) < kStirStep) return;
    const f32 heading = std::atan2(stirStep.y, stirStep.x);
    stirStep = {};
    if (stirHasLast) {
        f32 turn = heading - stirLastHeading;
        while (turn > 3.14159265f) turn -= 6.28318531f;   // const-ok: wrap to -pi..pi
        while (turn < -3.14159265f) turn += 6.28318531f;  // const-ok: wrap
        if (std::fabs(turn) < kStirFlip) {
            stirAngle -= turn * (180.0f / 3.14159265f); // const-ok: radians to degrees; y is up, so clockwise is negative
            stirTravel += std::fabs(turn) * (180.0f / 3.14159265f); // const-ok: radians to degrees
        }
    }
    stirLastHeading = heading;
    stirHasLast = true;
}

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
    if (running || actions.down("run")) g.buttons |= kButtonRun;
    if (actions.down("crouch")) g.buttons |= kButtonCrouch;
    if (primaryLatch || actions.down("primary")) g.buttons |= kButtonPrimary;
    if (secondaryLatch || actions.down("secondary")) g.buttons |= kButtonSecondary;
    if (fastLatch) g.buttons |= kButtonFast; // a press, kept until the next tick
    if (actions.down("fast")) g.buttons |= kButtonFastHeld;
    if (perkLatch) g.buttons |= kButtonPerk; // a press, kept until the next tick
    g.stirTurn = static_cast<i8>(std::clamp(std::lround(stirAngle / kStirTurnUnit), -127l, 127l)); // const-ok: i8 range
    return g;
}

} // namespace fusetag
