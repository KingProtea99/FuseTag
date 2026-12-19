#pragma once

#include "sim/World.h"
#include "view/tuning/JuiceTuning.h"

#include "mealkit/render/Renderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// Game feel on the view side (docs/ROADMAP.md M7): squash and stretch, lean, bob, hit spins, a marker over new taggers, short lights,
// and the post-effect / fov kicks. Driven by tick events (onEvent) and interpolated state (update); never feeds back into sim/.
// All numbers are in ViewTuning::juice, so they are tuned live from the [Tuning] panel's View tab.
namespace fusetag {

using mealkit::f64;

namespace ease {
inline f32 outCubic(f32 t) { const f32 u = 1.0f - t; return 1.0f - u * u * u; }
inline f32 outBack(f32 t) { // overshoots a little, then settles
    constexpr f32 c1 = 1.70158f, c3 = c1 + 1.0f; // const-ok: standard back easing constants
    const f32 u = t - 1.0f;
    return 1.0f + c3 * u * u * u + c1 * u * u;
}
inline f32 inOutSine(f32 t) { return 0.5f - 0.5f * std::cos(t * 3.14159265f); }
} // namespace ease

// Damped spring toward a target (frequency in Hz, damping 1 = critical, below 1 wobbles). Semi-implicit Euler on view time
struct Spring {
    f32 value = 0.0f, velocity = 0.0f;
    void update(f32 target, f32 frequency, f32 damping, f32 dt);
    void kick(f32 impulse) { velocity = std::clamp(velocity + impulse, -kMaxVelocity, kMaxVelocity); } // repeated kicks don't pile up
    static constexpr f32 kMaxVelocity = 8.0f; // const-ok: about the biggest single kick
};

// How one character is drawn this frame
struct PawnLook {
    Vec3 scale{1, 1, 1}; // multiplied into the body size
    mealkit::Quat rotation;
    Vec3 offset;         // bob, added to the position
    f32 flash = 0.0f;    // 0..1 toward white
};

class Juice {
public:
    void reset();
    void onEvent(const GameEvent& e, const World& world, u8 localPlayer, f64 now);
    // Every frame. positions = interpolated character centers (valid where has[slot]); now = view clock (frozen in hitstop)
    void update(const World& world, const std::array<Vec3, mealkit::session::kMaxPlayers>& positions,
                const std::array<bool, mealkit::session::kMaxPlayers>& has, f32 dt, f64 now, const JuiceTuning& t);

    PawnLook look(u32 slot) const;
    Vec3 velocity(u32 slot) const { return slot < m_pawns.size() ? m_pawns[slot].lastVelocity : Vec3{}; } // from interpolated motion
    bool attacked(u32 slot) const; // true once after this player swung (animation trigger)
    void addLights(std::vector<mealkit::render::PointLight>& lights) const;
    // Post and camera additions for this window's player
    void applyPost(mealkit::render::PostParams& post, f32 flashScale) const;
    f32 fovOffset() const { return m_fov.value; }
    // Seconds since this body changed form in a role swap (large when it never did): the smoke of view/Vfx.cpp
    f32 sinceTransform(u32 slot) const { return slot < m_pawns.size() ? static_cast<f32>(m_now - m_pawns[slot].transformedAt) : 1000.0f; }
    f32 speedK() const { return m_speedK; } // 0..1: how far above my usual pace I am (speed lines)
    f32 cameraDip() const { return m_dip.value; } // added to the camera target height (landing)

    // Marker popping over a new tagger. false = none now
    bool taggerMarker(Vec3& at, f32& scale, mealkit::Quat& rotation) const;
    // Afterimages of survivors while a speed boost runs (escape boost after a swap, hit boost)
    struct Ghost {
        u32 slot = 0;
        Vec3 position;
        f32 fade = 1.0f; // 1 newest .. 0 oldest
    };
    void ghosts(std::vector<Ghost>& out) const;

private:
    struct PawnFx {
        Spring squash, leanX, leanZ;
        Vec3 lastVelocity;
        Vec3 lastPosition;
        bool seen = false;
        f32 bobPhase = 0.0f;
        f64 flashUntil = 0.0, holdUntil = 0.0;
        f64 transformedAt = -1000.0; // when this body last changed form (a role swap)
        f32 spin = 0.0f, spinVelocity = 0.0f;
        std::array<Vec3, 8> trail{}; // afterimage positions, newest first
        u32 trailCount = 0;
        f64 nextTrail = 0.0;
        mutable bool attackTrigger = false; // consumed by attacked() during drawing
    };
    struct Light {
        mealkit::render::PointLight light;
        f64 start = 0.0, end = 0.0;
    };
    void addLight(Vec3 at, f32 range, Vec3 color, f32 seconds, f64 now);

    std::array<PawnFx, mealkit::session::kMaxPlayers> m_pawns{};
    std::array<Vec3, mealkit::session::kMaxPlayers> m_positions{};
    std::array<bool, mealkit::session::kMaxPlayers> m_has{};
    std::vector<Light> m_lights;
    JuiceTuning m_t;
    f64 m_now = 0.0;
    // This window's player
    u8 m_local = kNoPlayer;
    bool m_localDowned = false;
    Spring m_fov, m_dip;
    f32 m_speedK = 0.0f;
    u32 m_markerSlot = kNoSlot;
    f64 m_markerStart = -1.0;
};

} // namespace fusetag
