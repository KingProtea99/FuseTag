#include "view/Camera.h"

#include <algorithm>

using namespace mealkit;

namespace fusetag {

void GameCamera::load(const scene::Scene& flat, const CameraTuning& t) {
    brain.load(flat);
    brain.setFallback(t.fallback);
    orbiting = false;
}

bool GameCamera::control(Window& window, const input::Actions& actions, const CameraTuning& t) {
    // The mouse is captured (hidden, held at the window center) while playing. Losing focus (Alt+Tab) releases it; coming back,
    // the first click captures again and that click (until the button is up) isn't passed on, so it can't become an attack.
    const Input& mouse = window.input();
    if (!window.focused()) {
        waitingClick = true;
        swallowing = false;
    } else if (waitingClick && mouse.mousePressed(MouseButton::Left)) {
        waitingClick = false;
        swallowing = true;
    }
    if (swallowing && !mouse.mouseDown(MouseButton::Left)) swallowing = false;
    orbiting = window.focused() && !waitingClick;
    window.setCursorCaptured(orbiting);
    Vec2 l = actions.axis2("turn"); // gamepad stick: immediately, without holding
    if (orbiting) l += actions.axis2("look"); // the mouse is in pixels, up is +
    look += Vec2{l.x * t.orbitSensitivity, -l.y * t.orbitSensitivity};
    zoom -= actions.axis("zoom") * t.zoomStep;
    return orbiting && !swallowing;
}

void GameCamera::release(Window& window) {
    window.setCursorCaptured(false);
    orbiting = false;
    // A menu click (resume, close results) is the player's own choice: no extra click to capture, but a click still held when
    // play resumes isn't passed on either
    waitingClick = !window.focused();
    swallowing = window.input().mouseDown(MouseButton::Left);
}

void GameCamera::update(const World& world, const Pawn* followed, const Vec3* target, f32 dt, f32 fov, Vec3 shake, bool tagger,
                        const CameraTuning& t) {
    // Survivor and tagger profiles: the height and distances blend over profileBlend when the role changes
    const f32 want = tagger ? 1.0f : 0.0f;
    const f32 step = dt / std::max(t.profileBlend, 0.001f);
    profile += std::clamp(want - profile, -step, step);
    scene::VirtualCameraFields f = t.fallback;
    const auto mix = [&](f32 a, f32 b) { return a + (b - a) * profile; };
    f.height = mix(t.fallback.height, t.tagger.height);
    f.distance = mix(t.fallback.distance, t.tagger.distance);
    f.minDistance = mix(t.fallback.minDistance, t.tagger.minDistance);
    f.maxDistance = mix(t.fallback.maxDistance, t.tagger.maxDistance);
    brain.setFallback(f);
    camera::BrainInput in;
    in.dt = dt;
    in.look = look;
    in.zoom = zoom;
    in.hasTarget = target != nullptr;
    if (target) {
        const Vec3 right = cross(Vec3{0, 1, 0}, brain.flatForward()); // the camera's right: the character stands left of the center
        in.target = *target + right * t.shoulderOffset;
    }
    in.defaultFov = fov;
    in.shake = shake;
    const physics::BodyId ignore = followed ? followed->mover.body : physics::kInvalidBody;
    in.ray = [&world, ignore](Vec3 from, Vec3 to, f32& fraction) { // view-side query, changes nothing
        physics::RayHit hit;
        if (!world.physics.castRay(from, to - from, hit, ignore)) return false;
        fraction = hit.fraction;
        return true;
    };
    brain.update(in);
    look = {};
    zoom = 0.0f;
}

} // namespace fusetag
