#include "view/Vfx.h"
#include "sim/Queries.h"

#include "sim/Interact.h"
#include "sim/systems/Match.h"
#include "view/ViewTuning.h"
#include "sim/tuning/HealthTuning.h"
#include "sim/tuning/InfoTuning.h"
#include "sim/tuning/SwapTuning.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace mealkit;

namespace fusetag {
namespace {

constexpr f32 kPi = 3.14159265f;      // const-ok: pi
constexpr f32 kTau = 6.28318531f;     // const-ok: 2 pi

// Pseudo random 0..1 from a number (the same every frame and on every machine: effects need no state)
f32 hash01(u32 n) {
    n ^= n >> 16;  // const-ok: integer hash
    n *= 0x7feb352du;
    n ^= n >> 15;
    n *= 0x846ca68bu;
    n ^= n >> 16;
    return static_cast<f32>(n & 0xFFFFFFu) / 16777216.0f; // const-ok: 24 bit fraction
}

f32 fract(f32 x) { return x - std::floor(x); }

u32 withAlpha(u32 color, f32 alpha) {
    const u32 a = static_cast<u32>(std::lround(std::clamp(alpha, 0.0f, 1.0f) * 255.0f)); // const-ok: 8 bit alpha
    return (color & 0x00FFFFFFu) | (a << 24);
}

Vec3 flatDir(const Vec3& v) {
    const f32 len2 = v.x * v.x + v.z * v.z;
    return len2 < 1e-6f ? Vec3{0.0f, 0.0f, 1.0f} : Vec3{v.x, 0.0f, v.z} * (1.0f / std::sqrt(len2)); // const-ok: no direction: +z
}

struct Painter {
    render::DrawList& out;
    render::SpriteTextures& sprites;
    const Vec3 eye;
    std::vector<render::Particle> particles;

    // A glowing round dot (additive, soft edge: fades into what is behind it)
    void glow(const Vec3& at, f32 size, u32 color, f32 alpha, f32 softness = 0.8f) {
        if (alpha <= 0.002f || size <= 0.0f) return; // const-ok: invisible
        render::Particle p;
        p.position = at;
        p.size = size;
        p.color = withAlpha(color, alpha);
        p.flags = render::kParticleAdditive | render::particleSoftFlags(0.25f); // const-ok: soft edge distance
        p.softness = softness;
        particles.push_back(p);
    }
    // A plain dot (normal blending): steam, dust
    void puff(const Vec3& at, f32 size, u32 color, f32 alpha) {
        if (alpha <= 0.002f || size <= 0.0f) return; // const-ok: invisible
        render::Particle p;
        p.position = at;
        p.size = size;
        p.color = withAlpha(color, alpha);
        p.flags = render::particleSoftFlags(0.25f); // const-ok: soft edge distance
        p.softness = 0.9f; // const-ok: very soft
        particles.push_back(p);
    }
    // A picture lying on the floor (the quad's texture-up points along `heading`)
    void decal(const std::string& image, const Vec3& at, const Vec3& heading, f32 size, f32 spin, u32 color, f32 alpha, i32 layer = 0) {
        if (alpha <= 0.002f) return; // const-ok: invisible
        const render::SpriteTextures::Texture& tex = sprites.get(image);
        render::Sprite s;
        s.position = at;
        s.texture = tex.index;
        s.rotation = normalize(quatFromAxisAngle({0, 1, 0}, std::atan2(heading.x, heading.z) + spin) * quatFromAxisAngle({1, 0, 0}, kPi * 0.5f));
        s.width = s.height = size;
        s.color = withAlpha(color, alpha);
        s.layer = layer;
        out.addSprite(s);
    }
    // A picture standing upright in the plane whose normal is `normal` (a window), seen from both sides
    void wall(const std::string& image, const Vec3& at, const Vec3& normal, f32 width, f32 height, u32 color, f32 alpha) {
        if (alpha <= 0.002f) return; // const-ok: invisible
        const render::SpriteTextures::Texture& tex = sprites.get(image);
        for (u32 side = 0; side < 2; ++side) { // const-ok: front and back
            render::Sprite s;
            s.position = at + normal * (side ? -0.02f : 0.02f); // const-ok: off the glass plane
            s.texture = tex.index;
            s.rotation = quatFromAxisAngle({0, 1, 0}, std::atan2(-normal.x, -normal.z) + (side ? kPi : 0.0f));
            s.width = width;
            s.height = height;
            s.color = withAlpha(color, alpha);
            out.addSprite(s);
        }
    }
    // A picture that always faces the camera
    void billboard(const std::string& image, const Vec3& at, f32 size, f32 roll, u32 color, f32 alpha) {
        if (alpha <= 0.002f) return; // const-ok: invisible
        const render::SpriteTextures::Texture& tex = sprites.get(image);
        const Vec3 d = at - eye;
        const f32 len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
        if (len < 0.01f) return; // const-ok: on the camera
        render::Sprite s;
        s.position = at;
        s.texture = tex.index;
        s.rotation = normalize(quatFromAxisAngle({0, 1, 0}, std::atan2(d.x, d.z)) * quatFromAxisAngle({1, 0, 0}, -std::asin(std::clamp(d.y / len, -1.0f, 1.0f))) *
                               quatFromAxisAngle({0, 0, 1}, roll));
        s.width = s.height = size;
        s.color = withAlpha(color, alpha);
        s.layer = 1;
        out.addSprite(s);
    }
    ~Painter() {
        if (!particles.empty()) out.addParticles(particles.data(), particles.size());
    }
};

} // namespace

void drawVfx(const World& world, const WorldState& current, const std::array<Vec3, session::kMaxPlayers>& at, const std::array<bool, session::kMaxPlayers>& has,
             u32 local, const ViewTuning& look, const Juice& juice, f64 viewTime, render::SpriteTextures& sprites, const Vec3& eye, render::DrawList& out) {
    const JuiceTuning& j = look.juice;
    const f32 t = static_cast<f32>(viewTime);
    const u32 tick = current.tick;
    const f32 tickRate = static_cast<f32>(std::max(world.tickRate, 1u));
    const Pawn* mine = local < current.playerCount ? playerPawn(current, local) : nullptr;
    const bool mineTagger = local < current.playerCount && current.slots[local].role == Role::Tagger;
    Painter paint{out, sprites, eye, {}};
    const std::string kRing = "textures/vfx/aura_ring.png", kStar = "textures/vfx/star.png", kSeal = "textures/vfx/seal_grid.png";

    // Another body is drawn (and so gets effects) when it is in the open: not behind a wall for me (my own is always there)
    auto shown = [&](u32 slot, const Vec3& where) {
        if (slot >= session::kMaxPlayers || !has[slot] || slot >= current.playerCount) return false;
        if (slot == local || !mine) return true;
        const Vec3 d = where - at[local];
        if (d.x * d.x + d.z * d.z > j.auraSeeRange * j.auraSeeRange) return false;
        return lineOfSight(world, *mine, where);
    };

    for (u32 slot = 0; slot < current.playerCount; ++slot) {
        if (!has[slot]) continue;
        const PlayerSlot& p = current.slots[slot];
        const Vec3 center = at[slot];
        const Vec3 feet = center - Vec3{0.0f, look.footOffset, 0.0f};
        if (!shown(slot, center)) continue;
        const Vec3 v = juice.velocity(slot);
        const f32 speed = std::sqrt(v.x * v.x + v.z * v.z);
        const Vec3 dir = flatDir(v);
        const f32 seed = static_cast<f32>(slot) * 3.7f; // const-ok: a different phase for each body

        // ---- the tagger's purple aura: a rune circle on the floor and motes rising around the body (2)
        if (p.role == Role::Tagger) {
            f32 pulse = 1.0f, bright = 1.0f;
            if (!p.hold.ready(tick)) { // a new tagger, held in place: the aura swells and shrinks again (replaces the marker box)
                const f32 total = static_cast<f32>(std::max(tuningOf<SwapTuning>(world).tagHold.value, 1u));
                const f32 progress = 1.0f - static_cast<f32>(p.hold.remaining(tick)) / total;
                pulse += j.auraPulseScale * std::sin(progress * kPi);
                bright = 1.4f; // const-ok: brighter while held
            }
            const f32 size = 2.0f * j.auraRadius * (12.0f / 11.4f) * pulse; // const-ok: the picture's ring is 11.4 of 12 units
            const f32 breathe = 0.65f + 0.2f * std::sin(t * 2.0f + seed); // const-ok: slow breathing
            paint.decal(kRing, feet + Vec3{0.0f, 0.03f, 0.0f}, Vec3{std::sin(t * 0.35f + seed), 0.0f, std::cos(t * 0.35f + seed)}, size, 0.0f, j.auraColor.value,
                        breathe * bright, 0);
            paint.decal(kRing, feet + Vec3{0.0f, 0.035f, 0.0f}, Vec3{std::sin(-t * 0.6f + seed), 0.0f, std::cos(-t * 0.6f + seed)}, size * 0.62f, 0.0f, // const-ok: inner ring turns back
                        j.auraColor.value, breathe * 0.55f * bright, 0);
            paint.glow(feet + Vec3{0.0f, 0.1f, 0.0f}, size * 0.9f, j.auraColor.value, 0.10f * bright, 1.0f); // const-ok: a soft pool of light
            const u32 n = j.auraParticles;
            for (u32 i = 0; i < n; ++i) {
                const f32 life = 2.4f; // const-ok: seconds a mote rises
                const f32 phase = fract(t / life + hash01(i * 7919u + slot * 131u)); // const-ok: seeds
                const f32 a = hash01(i * 104729u + slot * 977u) * kTau + phase * 1.6f;      // const-ok: seeds, slow swirl
                const f32 r = (0.35f + 0.5f * hash01(i * 15485863u + slot)) * 1.3f * pulse; // const-ok: around the 1.3x body
                const Vec3 pos = feet + Vec3{std::cos(a) * r, 0.1f + phase * 2.6f, std::sin(a) * r}; // const-ok: up past the head
                paint.glow(pos, j.auraRadius * 0.09f * (1.0f - 0.6f * phase), j.auraColor.value, std::sin(phase * kPi) * 0.8f * bright, 0.7f);  // const-ok: fade in and out
            }
        }

        // ---- boost dust and wind: after a hit, a swap or a perk (6.1)
        if (p.role == Role::Survivor && speed > 1.0f) { // const-ok: standing still leaves nothing
            const Color* boost = nullptr;
            if (!p.hitBoost.ready(tick)) boost = &j.hitBoostColor;
            else if (!p.boost.ready(tick)) boost = &j.swapBoostColor;
            else if (!p.perkBoost.ready(tick) && p.perkBoostMul > 1.0f) boost = &j.perkBoostColor;
            if (boost) {
                const f32 every = std::max(j.boostPuffEvery, 0.02f), life = 0.55f; // const-ok: seconds a clump lives
                const u32 clumps = static_cast<u32>(life / every);
                for (u32 i = 0; i < clumps; ++i) {
                    const f32 clock = t + static_cast<f32>(i) * every;
                    const f32 age = std::fmod(clock, life);
                    const u32 cycle = static_cast<u32>(clock / life) * 64u + i + slot * 1013u; // const-ok: seed
                    const f32 k = age / life;
                    const Vec3 side{-dir.z, 0.0f, dir.x};
                    const f32 spread = (hash01(cycle) - 0.5f) * 0.5f * k;
                    const Vec3 pos = feet - dir * (0.2f + age * speed * 0.35f) + side * spread + Vec3{0.0f, 0.08f + 0.35f * k * (0.5f + hash01(cycle + 9u)), 0.0f}; // const-ok: kicked up and back
                    paint.puff(pos, 0.2f + 0.3f * k, boost->value, 0.55f * (1.0f - k));        // const-ok: dust grows and fades
                    paint.glow(pos, 0.12f * (1.0f - k), boost->value, 0.9f * (1.0f - k), 0.6f);  // const-ok: embers shrink
                }
                for (u32 k = 0; k < 5; ++k) { // a short wind streak behind the body
                    const f32 f = static_cast<f32>(k) / 5.0f;
                    paint.glow(center - dir * (0.5f + 0.35f * static_cast<f32>(k)) + Vec3{0.0f, 0.1f, 0.0f}, 0.2f * (1.0f - f), boost->value, 0.4f * (1.0f - f), 1.0f); // const-ok: streak
                }
            }
        }

        // ---- a role swap: the body is wrapped in smoke for a moment while it turns into its other form (the prop that is the same in both forms
        // changes first: that is in the model; here only the smoke and the flash of light)
        const f32 since = juice.sinceTransform(slot);
        if (since >= 0.0f && since < j.transformSeconds) {
            const f32 k = since / std::max(j.transformSeconds, 0.05f); // const-ok: no empty span
            for (u32 i = 0; i < 14; ++i) { // const-ok: smoke puffs
                const f32 a = hash01(i * 7727u + slot * 31u) * kTau + k * 2.0f;
                const f32 r = (0.15f + 0.45f * k) * (0.6f + 0.6f * hash01(i * 4099u));         // const-ok: widens as it turns
                const Vec3 pos = center + Vec3{std::cos(a) * r, (hash01(i * 211u + 3u) - 0.5f) * 1.5f, std::sin(a) * r}; // const-ok: round the body
                paint.puff(pos, 0.45f + 0.5f * k, j.transformColor.value, 0.75f * std::sin(k * kPi));                  // const-ok: rises and clears
            }
            paint.glow(center, 1.2f * std::sin(k * kPi), j.auraColor.value, 0.35f * std::sin(k * kPi), 1.0f); // const-ok: a flash of the aura color
        }

        // ---- stars while down or stunned: one fewer as the time runs out (6.5)
        const bool downed = p.role == Role::Survivor && p.health == Health::Downed;
        const bool stunned = !p.stunned.ready(tick);
        if (downed || stunned) {
            u32 count = 3; // const-ok: three stars
            if (downed && !stunned) {
                const f32 total = static_cast<f32>(std::max(tuningOf<HealthTuning>(world).downedToVulnerable.value, 1u));
                count = std::clamp(static_cast<u32>(std::ceil(3.0f * static_cast<f32>(p.recover) / total)), 1u, 3u); // const-ok: never fewer than one while down
            }
            const f32 height = look.juice.starHeight * (downed ? j.downedHeight : 1.0f);
            const Vec3 head = center + Vec3{0.0f, height, 0.0f};
            for (u32 k = 0; k < 3; ++k) { // const-ok: three orbit slots; the missing ones are the ones that went out
                if (k >= count) continue;
                const f32 a = t * 3.2f + static_cast<f32>(k) * kTau / 3.0f + seed; // const-ok: orbit speed
                paint.billboard(kStar, head + Vec3{std::cos(a) * j.starRadius, 0.04f * std::sin(a * 2.0f), std::sin(a) * j.starRadius}, j.starSize, a * 0.5f, j.starColor.value, 1.0f);
                paint.glow(head + Vec3{std::cos(a) * j.starRadius, 0.0f, std::sin(a) * j.starRadius}, j.starSize * 1.5f, j.starColor.value, 0.25f, 1.0f); // const-ok: halo
            }
            if (downed) { // a little bird around the other way
                const f32 a = -t * 2.1f + seed; // const-ok: orbit speed
                paint.glow(head + Vec3{std::cos(a) * j.starRadius * 1.5f, 0.12f, std::sin(a) * j.starRadius * 1.5f}, 0.1f, Color::rgb(120, 200, 255).value, 0.9f, 0.5f); // const-ok: a bird
            }
        }

        // ---- vulnerable: cracks of light on the body and steam leaking out, weaker as the recovery runs down (6.7)
        if (p.role == Role::Survivor && p.health == Health::Vulnerable) {
            const f32 weak = 1.0f - 0.6f * recoverFraction(world, slot); // const-ok: down to 40% by the end
            for (u32 k = 0; k < 3; ++k) { // const-ok: three cracks
                const f32 a = hash01(slot * 31u + k * 17u) * kTau + t * 0.2f; // const-ok: seeds, they drift round the body
                const Vec3 pos = center + Vec3{std::cos(a) * 0.3f, (static_cast<f32>(k) - 1.0f) * 0.4f, std::sin(a) * 0.3f}; // const-ok: on the body
                const f32 flicker = 0.55f + 0.45f * std::sin(t * 7.0f + static_cast<f32>(k) * 2.0f + seed); // const-ok: flicker
                paint.glow(pos, 0.16f, j.crackColor.value, 0.8f * flicker * weak, 0.5f);
            }
            for (u32 i = 0; i < 4; ++i) { // const-ok: four steam puffs in flight
                const f32 phase = fract(t / 1.6f + static_cast<f32>(i) * 0.25f + hash01(slot + 5u));       // const-ok: seconds a puff rises
                const u32 cycle = static_cast<u32>(t / 1.6f + static_cast<f32>(i) * 0.25f) * 8u + i + slot * 53u; // const-ok: seed
                const Vec3 pos = center + Vec3{(hash01(cycle) - 0.5f) * 0.5f, 0.2f + phase * 1.0f, (hash01(cycle + 3u) - 0.5f) * 0.5f}; // const-ok: leaks near the chest
                paint.puff(pos, 0.12f + 0.28f * phase, j.steamColor.value, 0.4f * std::sin(phase * kPi) * weak); // const-ok: grows and thins
            }
        }
    }

    // ---- what I can use glows softly, breathing (6.4; a blocked one dimmer)
    if (mine && local < current.playerCount && matchPlaying(world)) {
        const Interactions found = findInteractions(world, local);
        for (const Interaction* i : {&found.primary, &found.quick}) {
            if (i->kind == InteractKind::None) continue;
            const f32 glow = (i->blocked == InteractBlock::None ? j.promptGlow : j.promptBlockedGlow) * (0.7f + 0.3f * std::sin(t * 3.0f)); // const-ok: breathing
            paint.glow(i->at + Vec3{0.0f, 0.5f, 0.0f}, j.promptSize, j.promptColor.value, glow, 1.0f);
            paint.glow(i->at + Vec3{0.0f, 0.5f, 0.0f}, j.promptSize * 0.55f, j.promptColor.value, glow * 0.8f, 1.0f); // const-ok: a brighter core
        }
    }

    // ---- rune footprints, only for a tagger: left and right feet, fading out over the last of their life (6.6)
    if (mineTagger) {
        for (auto [id, f] : current.footprints) {
            if (!footprintVisibleTo(world, f, local)) continue;
            const PerkKind* eyePerk = perkOf(world, local, PerkEffect::HuntersEye);
            const f32 life = std::max(1.0f, static_cast<f32>(f.life) * (eyePerk ? eyePerk->amount : 1.0f));
            const f32 age = static_cast<f32>(tick - f.born) / life;
            const f32 fade = age <= j.footprintFadeFrom ? 1.0f : 1.0f - (age - j.footprintFadeFrom) / std::max(1.0f - j.footprintFadeFrom, 0.01f); // const-ok: no empty range
            const bool left = ((f.born / std::max(tuningOf<InfoTuning>(world).footprintEvery.value, 1u)) & 1u) == 0u;
            const Vec3 side{-f.heading.z, 0.0f, f.heading.x};
            // Laid on the surface actually under the foot (a view-only ray), not at the capsule's bottom: on crates, ramps and steps the capsule
            // sits a little into or above the top, and a decal at a fixed height fought with the surface (docs/IMPROVEMENTS_2026-12-09b.md 1.1)
            Vec3 at = f.position + side * (left ? j.footprintSide : -j.footprintSide);
            physics::RayHit hit;
            const Vec3 from = at + Vec3{0.0f, j.footprintProbe, 0.0f};
            if (world.physics.castRay(from, Vec3{0.0f, -2.0f * j.footprintProbe, 0.0f}, hit)) at.y = from.y - 2.0f * j.footprintProbe * hit.fraction; // const-ok: down and back
            paint.decal(left ? "textures/vfx/footprint_left.png" : "textures/vfx/footprint_right.png", at + Vec3{0.0f, j.footprintLift, 0.0f}, f.heading,
                        j.footprintSize, 0.0f, j.footprintColor.value, 0.9f * fade, -1);
        }
    }

    // ---- a sealed window shows the purple rune lattice in its frame (replaces the thin red bar)
    for (u32 i = 0; i < current.windowCount; ++i) {
        const WindowSpot& w = current.windows[i];
        if (w.sealed.ready(tick)) continue;
        const f32 left = static_cast<f32>(w.sealed.remaining(tick)) / tickRate;
        const f32 alpha = (0.55f + 0.2f * std::sin(t * 2.5f + static_cast<f32>(i))) * std::min(left, 1.0f); // const-ok: breathing, gone smoothly
        paint.wall(kSeal, Vec3{w.center.x, w.top + 0.5f, w.center.z}, w.axis, w.halfWidth * 2.0f, 1.0f, j.sealColor.value, alpha * 0.7f); // const-ok: the opening above the sill, kept light so the view through stays clear
    }
}

// Speed streaks (docs/IMPROVEMENTS_2026-12-09b.md 3.6). Stateless like the rest of this file: streak n is born at n / streakRate on the view clock,
// and a hash of n gives its direction, depth and whether it shows at this speed (more of them show the faster I go)
void drawSpeedStreaks(f32 speedK, f64 viewTime, const Vec3& eye, const Vec3& forward, const JuiceTuning& j, render::SpriteTextures& sprites,
                      render::DrawList& out) {
    if (speedK <= 0.0f || j.streakRate <= 0.0f || j.streakLife <= 0.0f) return;
    const Vec3 f = normalize(forward);
    const Vec3 right = normalize(cross(Vec3{0, 1, 0}, f));
    const Vec3 up = cross(f, right);
    // a quad whose +z is the view direction (it faces me) and whose +y is turned by `angle` around it
    const f32 yaw = std::atan2(f.x, f.z), pitch = std::asin(std::clamp(f.y, -1.0f, 1.0f));
    const Quat view = quatFromAxisAngle({0, 1, 0}, yaw) * quatFromAxisAngle({1, 0, 0}, -pitch);
    const render::SpriteTextures::Texture& tex = sprites.get("textures/vfx/streak.png");
    const f64 first = std::floor((viewTime - j.streakLife) * j.streakRate);
    const f64 last = std::floor(viewTime * j.streakRate);
    for (f64 n = std::max(first, 0.0); n <= last; n += 1.0) {
        const u32 id = static_cast<u32>(static_cast<u64>(n) & 0xFFFFFFFFu);
        auto hash = [id](u32 salt) { // 0..1
            u32 h = id * 0x9E3779B1u + salt * 0x85EBCA77u;
            h ^= h >> 15;
            h *= 0x2C1B3C6Du;
            h ^= h >> 12;
            return static_cast<f32>(h & 0xFFFFFFu) / static_cast<f32>(0xFFFFFFu);
        };
        if (hash(1) > speedK) continue; // thinned out at lower speeds
        const f32 age = static_cast<f32>(viewTime - n / j.streakRate) / j.streakLife; // 0..1
        if (age < 0.0f || age > 1.0f) continue;
        const f32 angle = hash(2) * 2.0f * kPi;
        const f32 depth = j.streakNear + (j.streakFar - j.streakNear) * hash(3);
        const f32 reach = depth * (j.streakClear + (1.0f - j.streakClear) * hash(4)); // off the middle of the screen
        const Vec3 radial = right * std::cos(angle) + up * std::sin(angle);
        render::Sprite sp;
        // it flies past: toward me and out from the middle as it ages
        sp.position = eye + f * (depth - j.streakSpeed * j.streakLife * age) + radial * (reach * (1.0f + 0.6f * age)); // const-ok: spreads as it nears
        sp.texture = tex.index;
        sp.rotation = normalize(view * quatFromAxisAngle({0, 0, 1}, angle - kPi * 0.5f));
        sp.width = j.streakWidth * (0.6f + 0.8f * hash(5)); // const-ok: some thicker
        sp.height = j.streakLength * (0.4f + 0.6f * speedK);  // const-ok: longer when faster
        sp.color = withAlpha(Color::rgb(255, 255, 255).value, j.streakAlpha * std::sin(age * kPi) * (0.5f + 0.5f * speedK)); // const-ok: in and out
        sp.layer = 2; // over the other effects
        out.addSprite(sp);
    }
}

} // namespace fusetag
