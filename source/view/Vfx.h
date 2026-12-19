#pragma once

#include "sim/World.h"
#include "view/Juice.h"

#include "mealkit/render/DrawList.h"
#include "mealkit/render/Sprites.h"

#include <array>

namespace fusetag {

struct ViewTuning;
struct JuiceTuning;


// Lasting effects drawn from the shown state (docs/IMPROVEMENTS_2026-12-09.md 2 and 6): the tagger's purple aura, boost dust, stars over a downed or
// stunned body, cracks and steam on a vulnerable survivor, the glow on what I can interact with, rune footprints (only taggers see them) and the rune
// lattice on a sealed window. Everything is a function of the state and the view clock (no per-effect state), so it is view only and the same after
// a snapshot restore. `effectScale` is the player's "screen flashes" setting (0 turns the speed effects off)
void drawVfx(const World& world, const WorldState& current, const std::array<mealkit::Vec3, mealkit::session::kMaxPlayers>& at,
             const std::array<bool, mealkit::session::kMaxPlayers>& has, u32 local, const ViewTuning& look, const Juice& juice, mealkit::f64 viewTime,
             mealkit::render::SpriteTextures& sprites, const mealkit::Vec3& eye, mealkit::render::DrawList& out);

// Speed streaks flying past the camera (2nd round 3.6): speedK 0..1 = how far above my usual pace (Juice::speedK) times the effects setting
void drawSpeedStreaks(mealkit::f32 speedK, mealkit::f64 viewTime, const mealkit::Vec3& eye, const mealkit::Vec3& forward, const JuiceTuning& tuning,
                      mealkit::render::SpriteTextures& sprites, mealkit::render::DrawList& out);

} // namespace fusetag
