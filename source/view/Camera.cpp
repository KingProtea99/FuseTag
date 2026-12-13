#include "view/Camera.h"

#include <algorithm>
#include <cmath>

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
    // Clicks are the primary action (input.bindings: left mouse), not keys read from the window
    if (!window.focused()) {
        waitingClick = true;
        swallowing = false;
    } else if (waitingClick && actions.pressed("primary")) {
        waitingClick = false;
        swallowing = true;
    }
    if (swallowing && !actions.down("primary")) swallowing = false;
    orbiting = window.focused() && !waitingClick;
    window.setCursorCaptured(orbiting && !freeCursor);
    window.setCursorVisible(!(orbiting && freeCursor)); // a free pointer that the game draws itself (herb mission cursor)
    Vec2 l = actions.axis2("turn"); // gamepad stick: immediately, without holding
    if (orbiting && !lockLook) l += actions.axis2("look"); // the mouse is in pixels, up is +
    look += Vec2{l.x * t.orbitSensitivity, -l.y * t.orbitSensitivity};
    zoom -= actions.axis("zoom") * t.zoomStep;
    return orbiting && !swallowing;
}

void GameCamera::release(Window& window, const input::Actions& actions) {
    window.setCursorCaptured(false);
    window.setCursorVisible(true);
    orbiting = false;
    // A menu click (resume, close results) is the player's own choice: no extra click to capture, but a click still held when
    // play resumes isn't passed on either
    waitingClick = !window.focused();
    swallowing = actions.down("primary");
}

void GameCamera::update(const World& world, const Pawn* followed, const Vec3* target, f32 dt, f32 fov, Vec3 shake, bool tagger,
                        const CabinetSpot* cabinet, const CameraTuning& t) {
    // Cabinet view: the look turns only the peek, within the limits; the third person camera holds still meanwhile
    const f32 hideStep = dt / std::max(t.cabinetBlend, 0.001f);
    hide = std::clamp(hide + (cabinet ? hideStep : -hideStep), 0.0f, 1.0f);
    if (cabinet) {
        const f32 degToRad = 3.14159265f / 180.0f; // const-ok: unit conversion
        peek.x = std::clamp(peek.x + look.x, -t.cabinetYaw * degToRad, t.cabinetYaw * degToRad);
        peek.y = std::clamp(peek.y + look.y, -t.cabinetPitch * degToRad, t.cabinetPitch * degToRad);
        hideFront = cabinet->front;
        hideEye = Vec3{cabinet->center.x, cabinet->floor + t.cabinetEye, cabinet->center.z} + cabinet->front * (cabinet->halfDepth + t.cabinetOut);
        look = {};
    } else if (hide <= 0.0f) {
        peek = {};
    }
    const f32 topStep = dt / std::max(t.topBlend, 0.001f);
    top = std::clamp(top + (topOn ? topStep : -topStep), 0.0f, 1.0f);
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

void GameCamera::apply(render::Viewport viewport, const CameraTuning& t, render::FrameParams& frame) const {
    brain.apply(viewport, t.nearPlane, t.farPlane, frame);
    if (top > 0.0f && hide <= 0.0f) { // above the cauldron, looking down at it, a little from behind where I looked
        const f32 k = top * top * (3.0f - 2.0f * top);
        const camera::CameraPose& third = brain.pose();
        const Vec3 thirdForward = rotate(third.rotation, Vec3{0, 0, 1});
        const Vec3 flat = brain.flatForward();
        const Vec3 topEye = topCenter + Vec3{0.0f, t.topHeight, 0.0f} - flat * t.topBack;
        const Vec3 eye = third.position + (topEye - third.position) * k;
        const Vec3 thirdLook = third.position + thirdForward * 5.0f; // const-ok: any point ahead
        const Vec3 lookAt = thirdLook + (topCenter - thirdLook) * k;
        const f32 width = viewport.width > 0.0f ? viewport.width : 1.0f;
        const f32 height = viewport.height > 0.0f ? viewport.height : 1.0f;
        frame.viewProj = lookAtLH(eye, lookAt, Vec3{0, 1, 0}) *
                         perspectiveReversedZ(third.fovDegrees * (3.14159265f / 180.0f), width / height, t.nearPlane, t.farPlane); // const-ok: degrees to radians
        frame.cameraPos = eye;
        frame.cameraForward = normalize(lookAt - eye);
        return;
    }
    if (hide <= 0.0f) return;
    // Out of the cabinet's door, turned by the peek; blended with the third person pose by a smoothstep of `hide`
    const f32 k = hide * hide * (3.0f - 2.0f * hide);
    const f32 baseYaw = std::atan2(hideFront.x, hideFront.z);
    const Quat cabinetRot = quatFromAxisAngle({0, 1, 0}, baseYaw + peek.x) * quatFromAxisAngle({1, 0, 0}, peek.y);
    const camera::CameraPose& third = brain.pose();
    const Vec3 eye = third.position + (hideEye - third.position) * k;
    const Quat rot = nlerp(third.rotation, cabinetRot, k);
    const Vec3 forward = rotate(rot, Vec3{0, 0, 1});
    const f32 width = viewport.width > 0.0f ? viewport.width : 1.0f;
    const f32 height = viewport.height > 0.0f ? viewport.height : 1.0f;
    frame.viewProj = lookAtLH(eye, eye + forward, rotate(rot, Vec3{0, 1, 0})) *
                     perspectiveReversedZ(third.fovDegrees * (3.14159265f / 180.0f), width / height, t.nearPlane, t.farPlane); // const-ok: degrees to radians
    frame.cameraPos = eye;
    frame.cameraForward = forward;
}

} // namespace fusetag
