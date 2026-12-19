#include "view/Juice.h"
#include "sim/Queries.h"
#include "sim/tuning/SpeedTuning.h"

#include <algorithm>

using namespace mealkit;

namespace fusetag {
namespace {

constexpr f32 kTau = 6.28318531f; // const-ok: 2π

} // namespace

void Spring::update(f32 target, f32 frequency, f32 damping, f32 dt) {
    const f32 w = kTau * frequency;
    velocity += (-(value - target) * w * w - 2.0f * damping * w * velocity) * dt;
    value += velocity * dt;
}

void Juice::reset() { *this = Juice{}; }

void Juice::addLight(Vec3 at, f32 range, Vec3 color, f32 seconds, f64 now) {
    Light l;
    l.light.position = at;
    l.light.range = range;
    l.light.color = color;
    l.start = now;
    l.end = now + seconds;
    m_lights.push_back(l);
}

void Juice::onEvent(const GameEvent& e, const World& world, u8 localPlayer, f64 now) {
    (void)world;
    const JuiceTuning& t = m_t;
    m_local = localPlayer;
    PawnFx* fx = e.player < m_pawns.size() ? &m_pawns[e.player] : nullptr;
    PawnFx* other = e.other < m_pawns.size() ? &m_pawns[e.other] : nullptr;
    switch (e.kind) {
    case EventKind::Land:
        if (fx) fx->squash.kick(std::max(t.landKickMax, t.landKick * e.value));
        if (e.player == localPlayer) m_dip.kick(t.landDip * e.value);
        break;
    case EventKind::Attack:
        if (fx) {
            fx->squash.kick(t.attackKick);
            fx->attackTrigger = true;
        }
        break;
    case EventKind::Hit:
        if (other) {
            other->squash.kick(t.hitKick);
            other->spinVelocity += t.hitSpin;
            other->flashUntil = now + t.flashSeconds;
        }
        addLight(e.position + Vec3{0.0f, 0.5f, 0.0f}, t.tagLightRange, t.tagLight, t.tagLightSeconds, now);
        if (e.player == localPlayer || e.other == localPlayer) m_fov.kick(t.fovTagKick * 0.5f);
        break;
    case EventKind::Push:
        if (fx) fx->squash.kick(t.attackKick);
        if (other) {
            other->squash.kick(t.hitKick * 0.5f); // const-ok: a shove is softer than a hit
            other->flashUntil = now + t.flashSeconds;
        }
        break;
    case EventKind::Downed:
        if (fx) fx->squash.kick(t.hitKick);
        break;
    case EventKind::Recovered:
        if (fx) fx->squash.kick(t.holdEndKick);
        break;
    case EventKind::Swap:
        if (fx) fx->transformedAt = now;
        if (other) other->transformedAt = now;
        if (fx) {
            fx->squash.kick(t.tagTaggerKick);
            fx->flashUntil = now + t.flashSeconds;
        }
        if (other) {
            other->squash.kick(t.tagVictimKick);
            other->spinVelocity += t.tagVictimSpin;
            other->flashUntil = now + t.flashSeconds;
        }
        m_markerSlot = e.other;
        m_markerStart = now;
        addLight(e.position + Vec3{0.0f, 0.5f, 0.0f}, t.swapLightRange, t.swapLight, t.swapLightSeconds, now);
        if (e.player == localPlayer || e.other == localPlayer) m_fov.kick(t.fovTagKick);
        break;
    case EventKind::HoldEnd:
        if (fx) fx->squash.kick(t.holdEndKick);
        break;
    case EventKind::NewTagger:
        m_markerSlot = e.player;
        m_markerStart = now;
        if (fx) fx->squash.kick(t.tagVictimKick * 0.5f);
        break;
    default: break;
    }
}

void Juice::update(const World& world, const std::array<Vec3, session::kMaxPlayers>& positions, const std::array<bool, session::kMaxPlayers>& has,
                   f32 dt, f64 now, const JuiceTuning& t) {
    m_t = t;
    m_now = now;
    m_positions = positions;
    m_has = has;
    const WorldState& s = world.state;
    if (dt <= 0.0f) return; // hitstop: everything holds still
    dt = std::min(dt, 0.05f); // const-ok: stalls don't explode the springs

    const bool localIn = m_local < s.playerCount;
    m_localDowned = localIn && isSurvivor(s.slots[m_local]) && s.slots[m_local].health == Health::Downed;

    for (u32 slot = 0; slot < session::kMaxPlayers; ++slot) {
        PawnFx& fx = m_pawns[slot];
        if (!has[slot]) {
            fx = PawnFx{};
            continue;
        }
        const Vec3 velocity = fx.seen ? (positions[slot] - fx.lastPosition) / dt : Vec3{};
        const Vec3 accel = fx.seen ? (velocity - fx.lastVelocity) / dt : Vec3{};
        fx.lastPosition = positions[slot];
        fx.lastVelocity = velocity;
        fx.seen = true;
        const PlayerSlot& p = s.slots[slot];
        // Afterimages while a speed boost runs (sampled every ghostInterval)
        const bool boosting = isSurvivor(p) && (!p.boost.ready(s.tick) || !p.hitBoost.ready(s.tick));
        if (boosting && now >= fx.nextTrail) {
            for (u32 k = static_cast<u32>(fx.trail.size()) - 1; k > 0; --k) fx.trail[k] = fx.trail[k - 1];
            fx.trail[0] = positions[slot];
            fx.trailCount = std::min<u32>(fx.trailCount + 1, std::min<u32>(t.ghostCount, static_cast<u32>(fx.trail.size())));
            fx.nextTrail = now + t.ghostInterval;
        }
        if (!boosting) fx.trailCount = 0;
        const f32 speed = std::sqrt(velocity.x * velocity.x + velocity.z * velocity.z);
        const bool grounded = std::fabs(velocity.y) < 0.5f; // const-ok: view guess of being on the ground

        // Squash target: stretched while rising, a little while running, shaking while a new tagger is held
        f32 target = std::clamp(velocity.y * t.airStretch, -t.airStretchMax, t.airStretchMax);
        if (grounded) target = t.runStretch * std::min(speed / t.runSpeed, 1.0f);
        if (isTagger(p) && !p.hold.ready(s.tick)) target += t.holdShake * std::sin(static_cast<f32>(now) * t.holdShakeRate * kTau);
        fx.squash.update(target, t.squashFrequency, t.squashDamping, dt);
        fx.squash.value = std::clamp(fx.squash.value, -0.6f, 0.8f); // const-ok: never flip or vanish

        // Lean into horizontal acceleration (tilt toward where it pushes)
        const f32 lx = std::clamp(accel.z * t.leanPerAccel, -t.leanMax, t.leanMax);
        const f32 lz = std::clamp(-accel.x * t.leanPerAccel, -t.leanMax, t.leanMax);
        fx.leanX.update(grounded ? lx : 0.0f, t.leanFrequency, t.leanDamping, dt);
        fx.leanZ.update(grounded ? lz : 0.0f, t.leanFrequency, t.leanDamping, dt);

        if (grounded) fx.bobPhase = std::fmod(fx.bobPhase + speed * t.bobCadence * dt, 1.0f);
        // Hit spin slows down to a stop
        fx.spin += fx.spinVelocity * dt;
        fx.spinVelocity *= std::max(0.0f, 1.0f - 4.0f * dt); // const-ok: spin friction (1/s)
        if (std::fabs(fx.spinVelocity) < 0.5f) fx.spin *= std::max(0.0f, 1.0f - 10.0f * dt); // const-ok: settle back to facing
    }

    // fov: wider with my speed, plus kicks
    f32 mySpeed = 0.0f;
    if (m_local < session::kMaxPlayers && has[m_local]) {
        const Vec3 v = m_pawns[m_local].lastVelocity;
        mySpeed = std::sqrt(v.x * v.x + v.z * v.z);
    }
    m_dip.update(0.0f, t.dipFrequency, t.dipDamping, dt);
    // Beyond the usual pace (a boost: hit, swap, perk) the view widens a lot and the speed lines come in; the reference is the role's own run speed
    m_speedK = 0.0f;
    if (m_local < session::kMaxPlayers && has[m_local] && m_local < world.state.playerCount) {
        const PlayerSlot& me = world.state.slots[m_local];
        const f32 base = (me.role == Role::Tagger ? tuningOf<SpeedTuning>(world).taggerSpeed : tuningOf<SpeedTuning>(world).survivorRun) * tuningOf<SpeedTuning>(world).speedScale;
        const f32 from = base * t.speedEffectStart, to = base * std::max(t.speedEffectFull, t.speedEffectStart + 0.01f); // const-ok: no empty range
        m_speedK = std::clamp((mySpeed - from) / (to - from), 0.0f, 1.0f);
    }
    // Running widens the view by fovRun: from walking pace (survivors; half the speed for taggers) up to the role's run speed
    f32 runK = std::min(mySpeed / std::max(t.runSpeed, 0.1f), 1.0f); // const-ok: no divide by zero
    if (m_local < session::kMaxPlayers && has[m_local] && m_local < world.state.playerCount) {
        const PlayerSlot& me = world.state.slots[m_local];
        const bool tagger = me.role == Role::Tagger;
        const f32 run = (tagger ? tuningOf<SpeedTuning>(world).taggerSpeed : tuningOf<SpeedTuning>(world).survivorRun) * tuningOf<SpeedTuning>(world).speedScale;
        const f32 walk = tagger ? run * 0.5f : tuningOf<SpeedTuning>(world).walk * tuningOf<SpeedTuning>(world).speedScale; // const-ok: taggers have no walk
        runK = std::clamp((mySpeed - walk) / std::max(run - walk, 0.1f), 0.0f, 1.0f); // const-ok: no divide by zero
    }
    m_fov.update(t.fovRun * runK + (t.fovSpeed - t.fovRun) * m_speedK, t.fovFrequency, t.fovDamping, dt);

    m_lights.erase(std::remove_if(m_lights.begin(), m_lights.end(), [now](const Light& l) { return now >= l.end; }), m_lights.end());
}

bool Juice::attacked(u32 slot) const {
    if (slot >= m_pawns.size() || !m_pawns[slot].attackTrigger) return false;
    m_pawns[slot].attackTrigger = false;
    return true;
}

PawnLook Juice::look(u32 slot) const {
    PawnLook out;
    if (slot >= m_pawns.size()) return out;
    const PawnFx& fx = m_pawns[slot];
    const f32 y = 1.0f + fx.squash.value;
    const f32 xz = 1.0f / std::sqrt(std::max(y, 0.2f)); // const-ok: keep the volume
    out.scale = {xz, y, xz};
    out.rotation = normalize(quatFromAxisAngle({1, 0, 0}, fx.leanX.value) * quatFromAxisAngle({0, 0, 1}, fx.leanZ.value) *
                             quatFromAxisAngle({0, 1, 0}, fx.spin));
    out.offset = {0.0f, m_t.bobHeight * std::fabs(std::sin(fx.bobPhase * kTau * 0.5f)), 0.0f};
    if (m_now < fx.flashUntil) out.flash = static_cast<f32>((fx.flashUntil - m_now) / std::max(m_t.flashSeconds, 0.01f));
    return out;
}

bool Juice::taggerMarker(Vec3& at, f32& scale, Quat& rotation) const {
    const JuiceTuning& t = m_t;
    if (m_markerSlot >= m_has.size() || !m_has[m_markerSlot] || m_markerStart < 0.0) return false;
    const f32 since = static_cast<f32>(m_now - m_markerStart);
    if (since >= t.markerSeconds) return false;
    at = m_positions[m_markerSlot] + Vec3{0.0f, 0.9f, 0.0f}; // const-ok: pawn half height (top of the head)
    constexpr f32 kPop = 0.25f; // const-ok: pop-in and fade-out time (s)
    const f32 grow = ease::outBack(std::min(since / kPop, 1.0f));
    const f32 shrink = std::clamp((t.markerSeconds - since) / kPop, 0.0f, 1.0f);
    scale = t.markerSize * grow * shrink;
    at = at + Vec3{0.0f, t.markerHeight + 0.1f * std::sin(since * 18.0f), 0.0f}; // const-ok: little bounce
    rotation = quatFromAxisAngle({0, 1, 0}, since * 6.0f) * quatFromAxisAngle({0, 0, 1}, 0.785398f); // const-ok: spinning diamond
    return true;
}

void Juice::ghosts(std::vector<Ghost>& out) const {
    for (u32 slot = 0; slot < m_pawns.size(); ++slot) {
        const PawnFx& fx = m_pawns[slot];
        for (u32 k = 1; k < fx.trailCount; ++k) // [0] is about where the body is now
            out.push_back({slot, fx.trail[k], 1.0f - static_cast<f32>(k) / static_cast<f32>(fx.trailCount)});
    }
}

void Juice::addLights(std::vector<render::PointLight>& lights) const {
    for (const Light& l : m_lights) {
        const f32 k = 1.0f - static_cast<f32>((m_now - l.start) / std::max(l.end - l.start, 0.001));
        render::PointLight p = l.light;
        p.color = p.color * (k * k);
        lights.push_back(p);
    }
}

void Juice::applyPost(render::PostParams& post, f32 flashScale) const {
    if (m_localDowned) post.vignette = std::max(post.vignette, m_t.dangerVignette * flashScale);
}

} // namespace fusetag
