#include "view/HerbMission.h"

#include <algorithm>
#include <cmath>

namespace fusetag {

using namespace mealkit;

namespace {

enum Kind : u32 { Moonpetal, Embermoss, Frostroot, Starcap, Mandrake, Wispbloom };

constexpr f32 kDotHalf = 28.0f;       // const-ok: the dots are 56 x 56 in the .ui files
constexpr f32 kWindowX = (1920.0f - kMissionWidth) * 0.5f;   // const-ok: the window is centered on the 1920 x 1080 board (assets/ui/herb_*.ui)
constexpr f32 kWindowY = (1080.0f - kMissionHeight) * 0.5f;  // const-ok: same
constexpr f32 kCursorHalf = 14.0f;    // const-ok: the cursor is 28 x 28
constexpr f32 kPlayTop = 96.0f;       // const-ok: below the title and bars
constexpr f32 kPlayBottom = 440.0f;   // const-ok: above the hint line
constexpr f32 kPlaySide = 64.0f;      // const-ok: margin left and right
constexpr f32 kMirrorY = 410.0f;      // const-ok: moonpetal's mirror rides along the bottom
constexpr f32 kFlowerY = 150.0f;      // const-ok: and the flower sits near the top
constexpr f32 kWispSwing = 230.0f;    // const-ok: wisps swing this far either side of the middle
constexpr f32 kMandrakeRise = 140.0f; // const-ok: a mandrake pulled all the way is this far up

f32 dist2(Vec2 a, Vec2 b) { return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y); }

} // namespace

f32 MissionGame::random01() {
    m_rng ^= m_rng << 13; // xorshift32: the minigames aren't part of the simulation
    m_rng ^= m_rng >> 17;
    m_rng ^= m_rng << 5;
    return static_cast<f32>(m_rng & 0xFFFFFF) / static_cast<f32>(0x1000000); // const-ok: 24 bits to 0..1
}

void MissionGame::scatter(u32 count, const MissionTuning& t) {
    (void)t;
    const f32 minGap = kDotHalf * 3.2f; // const-ok: dots well apart
    for (u32 i = 0; i < count; ++i) {
        Vec2 at;
        for (u32 attempt = 0; attempt < 64; ++attempt) { // const-ok: tries before giving up on the gap
            at = {kPlaySide + random01() * (kMissionWidth - 2.0f * kPlaySide), kPlayTop + kDotHalf + random01() * (kPlayBottom - kPlayTop - 2.0f * kDotHalf)};
            bool clear = true;
            for (u32 k = 0; k < i; ++k) clear = clear && dist2(at, m_dot[k]) >= minGap * minGap;
            if (clear) break;
        }
        m_dot[i] = at;
    }
}

void MissionGame::start(u32 herb, u32 source, u32 seed, const MissionTuning& t) {
    m_active = true;
    m_herb = herb % kMissionKinds;
    m_source = source;
    m_rng = seed * 2654435761u + 1u; // const-ok: Knuth's multiplicative hash, never 0
    m_result = Result::None;
    m_elapsed = m_resultAge = 0.0f;
    m_cursor = {kMissionWidth * 0.5f, kMissionHeight * 0.5f};
    m_meter = m_hold = m_timer = m_puff = 0.0f;
    m_step = m_mistakes = 0;
    m_idle = 0.0f;
    m_touched = false;
    m_havePointer = false;
    vm = HerbMissionVm{};
    u32 dots = 0;
    switch (m_herb) {
    case Moonpetal: m_base = kPlaySide + 60.0f + random01() * (kMissionWidth - 2.0f * kPlaySide - 120.0f); break; // const-ok: away from the edges
    case Embermoss: m_meter = t.emberLow * 0.5f; break; // const-ok: starts cool
    case Frostroot: dots = std::min(t.frostCracks, 6u), scatter(dots, t); break; // const-ok: list size
    case Starcap: dots = std::min(t.stars, 6u), scatter(dots, t); break;          // const-ok: list size
    case Mandrake: m_timer = t.mandrakeShiverMin + random01() * (t.mandrakeShiverMax - t.mandrakeShiverMin); break;
    case Wispbloom:
        dots = std::min(t.wisps, 4u); // const-ok: lanes
        for (u32 i = 0; i < dots; ++i) {
            m_phase[i] = random01() * 6.2831853f; // const-ok: a full turn
            m_dot[i] = {kMissionWidth * 0.5f, kPlayTop + 50.0f + static_cast<f32>(i) * 70.0f}; // const-ok: one lane each
        }
        break;
    default: break;
    }
    vm.dotsCount = dots;
    for (u32 i = 0; i < dots; ++i) vm.dots[i].label = m_herb == Starcap ? std::to_string(i + 1) : std::string{};
    update(0.0f, {}, false, false, t);
}

void MissionGame::finish(Result r) {
    if (m_result != Result::None) return;
    m_result = r;
    m_resultAge = 0.0f;
}

void MissionGame::update(f32 dt, const Vec2* pointer, bool down, bool pressed, const MissionTuning& t) {
    if (!m_active) return;
    m_elapsed += dt;
    if (m_result != Result::None) {
        m_resultAge += dt;
        pressed = false;
        pointer = nullptr;
    }
    const bool playing = m_result == Result::None;
    // The cursor is the OS pointer (board units, relative to the mission window), held inside the play area. The move this frame
    // (up is +, what the games read as "mouse") is how far the cursor went, so a pointer that leaves the area stops counting
    Vec2 mouse;
    if (pointer) {
        const Vec2 at{std::clamp(pointer->x - kWindowX, kPlaySide * 0.5f, kMissionWidth - kPlaySide * 0.5f),
                      std::clamp(pointer->y - kWindowY, kPlayTop, kPlayBottom)};
        if (m_havePointer) mouse = {at.x - m_cursor.x, m_cursor.y - at.y};
        m_cursor = at;
        m_havePointer = true;
    }
    if (length(mouse) > 0.5f || down) { // const-ok: a still mouse jitters under half a pixel
        m_idle = 0.0f;
        m_touched = true;
    } else {
        m_idle += dt;
    }
    const u32 dots = vm.dotsCount;
    switch (m_herb) {
    case Moonpetal: {
        m_cursor.y = kMirrorY;
        const f32 flower = m_base + std::sin(m_elapsed * t.moonDriftSpeed) * t.moonDrift;
        vm.aligned = std::fabs(m_cursor.x - flower) <= t.moonReach;
        vm.flowerX = flower - 32.0f;       // const-ok: the flower picture is 64 x 64
        vm.flowerY = kFlowerY - 32.0f;     // const-ok: same
        if (playing) m_hold = vm.aligned ? m_hold + dt : std::max(0.0f, m_hold - dt * 0.5f); // const-ok: slips back slower
        vm.progress = std::min(1.0f, m_hold / std::max(t.moonHold, 0.01f));
        if (vm.progress >= 1.0f) finish(Result::Success);
        break;
    }
    case Embermoss: {
        if (pressed) m_meter += t.emberPuff, m_puff = 1.0f;
        if (playing) m_meter = std::max(0.0f, m_meter - t.emberCool * dt);
        m_puff = std::max(0.0f, m_puff - dt * 4.0f); // const-ok: a quarter-second flash
        vm.pop = 1.0f + m_puff * 0.35f;               // const-ok: how much a puff swells the ember
        vm.bandLow = t.emberLow;
        vm.bandWidth = std::max(0.0f, t.emberHigh - t.emberLow);
        vm.inBand = m_meter >= t.emberLow && m_meter <= t.emberHigh;
        if (playing && vm.inBand) m_hold += dt;
        vm.danger = std::min(1.0f, m_meter);
        vm.progress = std::min(1.0f, m_hold / std::max(t.emberHold, 0.01f));
        if (m_meter >= 1.0f) finish(Result::Fail);
        else if (vm.progress >= 1.0f) finish(Result::Success);
        break;
    }
    case Frostroot: {
        const f32 slot = t.frostShow + 0.15f; // const-ok: a short gap between flashes
        vm.showing = playing && m_timer < slot * static_cast<f32>(dots);
        if (vm.showing) {
            m_timer += dt;
        } else if (pressed && dots > 0) {
            u32 hit = dots;
            for (u32 i = 0; i < dots; ++i)
                if (dist2(m_cursor, m_dot[i]) <= t.frostReach * t.frostReach) hit = i;
            if (hit == m_step) {
                ++m_step;
            } else if (hit < dots && hit > m_step) { // the wrong crack: count it and show the order again
                ++m_mistakes;
                m_step = 0;
                m_timer = 0.0f;
            }
        }
        const u32 showingIndex = vm.showing ? static_cast<u32>(m_timer / slot) : dots;
        const bool flashOn = vm.showing && std::fmod(m_timer, slot) < t.frostShow;
        for (u32 i = 0; i < dots; ++i) {
            vm.dots[i].lit = flashOn && i == showingIndex;
            vm.dots[i].done = i < m_step;
        }
        vm.progress = dots ? static_cast<f32>(m_step) / static_cast<f32>(dots) : 1.0f;
        vm.danger = t.frostMistakes ? static_cast<f32>(m_mistakes) / static_cast<f32>(t.frostMistakes) : 0.0f;
        if (t.frostMistakes && m_mistakes >= t.frostMistakes) finish(Result::Fail);
        else if (m_step >= dots) finish(Result::Success);
        break;
    }
    case Starcap: {
        if (playing) {
            if (!down) m_step = 0; // let go before the last star: start over
            else if (m_step < dots && dist2(m_cursor, m_dot[m_step]) <= t.starReach * t.starReach) ++m_step;
        }
        for (u32 i = 0; i < dots; ++i) vm.dots[i].lit = vm.dots[i].done = i < m_step;
        vm.progress = dots ? static_cast<f32>(m_step) / static_cast<f32>(dots) : 1.0f;
        if (m_step >= dots) finish(Result::Success);
        break;
    }
    case Mandrake: {
        m_timer -= dt;
        if (m_timer <= 0.0f) {
            vm.shiver = !vm.shiver;
            m_timer = vm.shiver ? t.mandrakeShiver : t.mandrakeShiverMin + random01() * (t.mandrakeShiverMax - t.mandrakeShiverMin);
        }
        const f32 pull = down && playing ? std::max(0.0f, -mouse.y) : 0.0f; // pulled down (look y is up-positive)
        m_hold += pull;
        if (vm.shiver) m_meter += pull * t.mandrakeScream;
        m_meter = std::max(0.0f, m_meter - t.mandrakeCalm * dt);
        vm.progress = std::min(1.0f, m_hold / std::max(t.mandrakePull, 1.0f));
        vm.danger = std::min(1.0f, m_meter);
        vm.rise = -vm.progress * kMandrakeRise;
        vm.shake = vm.shiver ? std::sin(m_elapsed * 70.0f) * 6.0f : 0.0f; // const-ok: a fast small tremble
        if (m_meter >= 1.0f) finish(Result::Fail);
        else if (vm.progress >= 1.0f) finish(Result::Success);
        break;
    }
    case Wispbloom: {
        const f32 mouth = kMissionWidth * 0.5f;
        bool caught = false;
        for (u32 i = 0; i < dots; ++i) {
            if (vm.dots[i].done) continue;
            const f32 speed = t.wispSpeed * (1.0f + 0.23f * static_cast<f32>(i)); // const-ok: each lane a little faster
            m_dot[i].x = mouth + std::sin(m_elapsed * speed + m_phase[i]) * kWispSwing;
            vm.dots[i].lit = std::fabs(m_dot[i].x - mouth) <= t.wispMouth;
            if (pressed && !caught && vm.dots[i].lit) {
                vm.dots[i].done = true;
                caught = true;
                ++m_step;
            }
        }
        vm.progress = dots ? static_cast<f32>(m_step) / static_cast<f32>(dots) : 1.0f;
        if (m_step >= dots) finish(Result::Success);
        break;
    }
    default: finish(Result::Success); break;
    }
    for (u32 i = 0; i < dots; ++i) {
        vm.dots[i].x = m_dot[i].x - kDotHalf;
        vm.dots[i].y = m_dot[i].y - kDotHalf;
    }
    vm.cursorX = m_cursor.x - kCursorHalf;
    vm.cursorY = m_cursor.y - kCursorHalf;
    vm.cursorDown = down;
    vm.playing = m_result == Result::None;
    vm.success = m_result == Result::Success;
    vm.fail = m_result == Result::Fail;
    updateGhost(t);
}

// The pointer shows the move each game wants, looping: where to go, and when to press (its tip is the image's top left)
void MissionGame::updateGhost(const MissionTuning& t) {
    vm.ghost = vm.playing && (!m_touched || m_idle >= t.ghostIdle);
    vm.ghostDown = false;
    if (!vm.ghost) return;
    const f32 loop = std::max(t.ghostLoop, 0.2f); // const-ok: no divide by zero
    const f32 k = std::fmod(m_elapsed, loop) / loop;
    const f32 ease = k * k * (3.0f - 2.0f * k);
    Vec2 at{kMissionWidth * 0.5f, kMissionHeight * 0.5f};
    bool down = false;
    const u32 dots = vm.dotsCount;
    auto along = [&](f32 u) { // through the dots in order, u = 0..1
        if (dots == 0) return at;
        const f32 x = std::clamp(u, 0.0f, 0.999f) * static_cast<f32>(dots);
        const u32 i = static_cast<u32>(x);
        const f32 f = std::min(1.0f, (x - static_cast<f32>(i)) * 1.6f); // const-ok: arrive, then rest on the dot
        const Vec2 a = i == 0 ? Vec2{m_dot[0].x - 90.0f, m_dot[0].y + 60.0f} : m_dot[i - 1]; // const-ok: come in from aside
        return Vec2{a.x + (m_dot[i].x - a.x) * f, a.y + (m_dot[i].y - a.y) * f};
    };
    switch (m_herb) {
    case Moonpetal: { // slide the mirror under the flower and wait there
        const f32 flower = vm.flowerX + 32.0f; // const-ok: the flower picture's middle
        const f32 from = flower + (flower > kMissionWidth * 0.5f ? -200.0f : 200.0f); // const-ok: start aside
        at = {from + (flower - from) * std::min(1.0f, ease * 1.5f), kMirrorY}; // const-ok: then rest
        break;
    }
    case Embermoss: // tap, tap, tap on the ember
        at = {320.0f, 205.0f}; // const-ok: the ember's middle
        down = std::fmod(m_elapsed, 0.32f) < 0.12f; // const-ok: quick taps
        break;
    case Frostroot: { // the cracks in order, a press on each (after the order was shown)
        if (vm.showing) break;
        const f32 x = k * static_cast<f32>(dots);
        at = along(k);
        down = dots && (x - std::floor(x)) > 0.65f; // const-ok: press after arriving
        break;
    }
    case Starcap: // hold the button and drag through the stars in order
        at = along(k);
        down = true;
        break;
    case Mandrake: // hold the button and pull down, again and again
        at = {320.0f, 250.0f + ease * 140.0f}; // const-ok: on the mandrake, down a good way
        down = k < 0.85f; // const-ok: let go at the bottom
        break;
    case Wispbloom: { // stay at the mouth, click when a wisp passes it
        at = {kMissionWidth * 0.5f, kPlayTop + 140.0f}; // const-ok: on the mouth
        for (u32 i = 0; i < dots; ++i) down = down || (vm.dots[i].lit && !vm.dots[i].done);
        break;
    }
    default: break;
    }
    vm.ghostX = at.x;
    vm.ghostY = at.y;
    vm.ghostDown = down;
}

} // namespace fusetag
