# FuseTag roadmap

Order of work for the first shippable version of **rules v2** (asymmetric tag: 2 taggers, 6 survivors, herbs → cauldron → statue, role swaps). Rules are in `docs/DESIGN.md`; engine problems found on the way go in `docs/ENGINE_NOTES.md`. Only work an agent can build and check without a person is listed here: what needs real players, other PCs, minimum spec hardware or a clean PC is in `docs/ROADMAP_HUMAN.md`.

The fuse version (rewritten 2026-12-07) is in git history up to `efaccfe`. Its finished parts that v2 keeps are listed under M0.

## How to work

- **Done means**: `build.bat` OK, `mp_test.ps1 -Clients 3 -Ticks 900` PASS (and `-Headless -Clients 3 -Ticks 3000` for rule changes), scenario tests in `tests/` pass, and a screen capture checked by eye. A milestone is done when all its items are and a short play session with bots feels right.
- **Commits**: one local commit per item. Changing `sim/`, tuning, scenes or tables changes replays and scenarios: re-record and update them in the same commit.
- **Where things go** (engine `docs/CODING_MODEL.md` "Where to put numbers"):
  - Rules and anything that decides who wins → `sim/` + `Tuning` (`assets/game.tuning`). Deterministic, in the content hash.
  - Rows of the same shape (character sets, perks, herbs, statue looks) → tables in `source/sim/Tables.h` + `assets/tables/`.
  - Per-map values (herb sources, cauldrons, windows, cabinets, barriers) → scene objects (`sim/Objects.h`).
  - **All game feel and visuals** → `view/` + `ViewTuning` (`assets/view.tuning`) or `assets/feedback.table`. The simulation only reports *what happened* through `world.events`; it never waits on an animation.
  - Anything bots or perks read (footprints, cauldron noise, terror radius checks) lives in `sim/`, even if only one role sees it on screen.
- **Hidden information** is a rendering rule only (lockstep shares all state): cabinets, footprints shown only to taggers, statue disguise. Accepted; noted in `ENGINE_NOTES.md`.
- **Engine is frozen for v1.0** (fix-only since v0.9). Game feel is built in `view/` with what the renderer already exposes (feedback table, `render::instanceFlash`, view-side `PointLight`s, instance transforms, material rim/emissive/dissolve, Toon + outline, post, camera fov). Generally useful finds go in `ENGINE_NOTES.md` as v1.x candidates.
- **Budget**: minimum spec is Intel 11th-gen Xe at 1280×720. Every visual milestone ends with `FuseTag.exe --benchmark 30` on the busiest scene: ≥ 60 fps, GPU within the project budget, ≤ 4 point lights per object.
- **Accessibility**: every shake, flash, hit stop and strobe goes through the feedback table or reads the player settings (`gameplay.shakeScale`, `flashScale`, `hitStop`). Heartbeat and cauldron light pulses stay under 3 big brightness changes per second.

---

## M0. Kept from the fuse version (done)

- [x] Graybox test map `scenes/graybox.scene` and test arenas `scenes/tests/cage.scene`, `rules.scene`.
- [x] Role swap core in `sim/Tag.cpp`: swap on one tick, `tagHold`, `tagBackImmunity`, `escapeBoost`.
- [x] Rule zones and timers (`sim/Rules.cpp`, `tables/flow.table`, `RuleZone`/`RuleTimer`).
- [x] `MatchFlow` (waiting, countdown, rounds, results) in `sim/Match.cpp`.
- [x] Nav-grid bots with a reaction delay (`sim/Bots.cpp`), debug UI cheats as confirmed commands.
- [x] Juice toolkit (`view/Juice.*`: easing, springs, per-pawn squash/stretch/lean), third-person spring-arm camera, landing dip.
- [x] Feedback table, `sounds.events` with synthesized clips (`art/sounds/make_sounds.py`), Blender model script (`art/blender/make_models.py`), animation table, Toon + outline style.
- [x] Test tooling: scenarios, replay, `mp_test` with lag/jitter/loss.

---

## M1. Rules v2 core on the graybox

Goal: 8 capsules (2 taggers, 6 survivors, players + bots) where taggers hit, down and grab survivors and roles swap. No herbs yet.

Done 2026-12-08 (one commit). Notes for later milestones:
- Downed survivors are ghost pawns (no physics body, `moveGhost` rays) because collision filters can't change at runtime (`ENGINE_NOTES.md`).
- Bots: taggers grab the nearest downed or chase the nearest hittable survivor and swing in reach; survivors flee inside `botFleeRadius`, else heal injured survivors within `botHealRadius`; the downed crawl away. In a 12-minute graybox bot match nobody recovers from downed by the timer (every down becomes a swap): check in M5's balance pass.
- Placeholder look until M7/M8: taggers are the player color mixed with crimson and 15% bigger, the downed are flattened, the fuse version's sounds stand in (`game.feedback`). The lobby's choice picks the character set until the M6 loadout screen.
- Mouse look is always on during play (right click is the ability); the `orbit` action is gone.

**Clean out the fuse version**
- [x] Remove `sim/Fuse.cpp`, `sim/Items.cpp`, `sim/Props.cpp`, `sim/Hide.cpp`, `tables/items.table`, `HideSpot`/`Prop`/`ItemCrate` objects, the bomb/crate/bush/pile models from `packInclude`, fuse/item/hide views and HUD parts, and their scenarios (`fuse_rules`, `elimination`).
- [x] Remove jump and stamina sprint; survivors run by default, `walk` toggle and `crouch` (no footprints, no noise).

**State and tuning**
- [x] `PlayerSlot`: `role` (tagger/survivor/escaped), `health` (healthy/vulnerable/downed), recovery timer, `setId`, perk ids, attack cooldown, ability cooldown, escape order/tick. `WorldState`: `matchEnd`.
- [x] `Tuning`: all keys in `DESIGN.md` "Tuning keys" that M1 uses (`matchTime`, `taggerCount`, state timers, `healMultiplier`, swap, attack, speeds).
- [x] Loadout (`sim/Loadout.h`): set + 3 perks; `Headless::startWorld` reads it, `World::reset` copies it into slots. Bots pick a set at random with `Pcg32` (perks in M4).
- [x] `tables/sets.table`: 4 sets (ability, cooldown; herbs in M2). Forms are capsules with a color for now.

**Rules (`sim/`, one file per system)**
- [x] Start: 2 random taggers from the match seed.
- [x] `sim/Attack.cpp`: melee with range and lunge, hit/miss cooldowns, hit boost on the survivor, no hits during `tagBackImmunity`.
- [x] `sim/Health.cpp`: healthy → vulnerable → downed, recovery timers (reset on hit), healing by holding interact (3× cap), downed crawl speed.
- [x] `sim/Tag.cpp`: swap by holding interact 1 s next to a downed survivor; cancel on range or letting go (barrier stun in M3); on swap: forms, Healthy, boosts, immunity, ability cooldown reset.
- [x] Collision: all pawns block each other except downed survivors.
- [x] `sim/Match.cpp`: 12-minute timer, ends when no survivors are left or time runs out, endgame shortening at ≤ 2 survivors; `MatchFlow` with 1 round.

**Events**
- [x] `GameEvent` kinds: `Attack`, `Miss`, `Hit` (from, to, new state), `Downed`, `Recovered`, `HealStart`/`HealEnd`, `GrabStart`/`GrabCancel`, `Swap` (old tagger, new tagger, position), `NewTagger`, `EndgameStart`, `MatchEnd`.

**Tests**
- [x] Cage scenarios: `attack_rules` (first hit, cooldown, hit boost, downing), `swap_rules` (grab, swap tick, immunity, ability reset, ghost body, a second grab cancelled), and `health_rules` on the graybox (timers, healing at 3×).
- [x] `round_flow` for a bot match (hits, downs, swaps, heals counted, ends on time); `rule_rows` for 8 seats; replay re-recorded; `mp_test` with lag.

---

## M2. Herbs, cauldrons, escape

Goal: survivors can win. A bot match on the graybox ends with some escapes.

Done 2026-12-08 (one commit). In a 12-minute graybox bot match (seed 7) 3 survivors escape; 62 swaps, 1 failed timing check, no kicks
(the one-cauldron test map `scenes/tests/one_cauldron.scene` makes survivors compete, so `cauldron_rules` sees a kick).
- Sources and cauldrons are fixed arrays in `WorldState` (at most 16 and 8 per scene), dropped herbs a `Pool`. Each herb taken from a
  source has its own refill timer; a dropped herb going back adds to its source's stock up to its maximum.
- Statue looks are view-only rows for now (`size`, `color`); the escaped player picks one with the HUD buttons (the cursor is freed),
  sent as `StatueChoice`. Statues are pawns with a `statueMass` capsule and get input like anyone (bots stand still until M5).
- Bots also kick: a survivor holding all three herbs when every cauldron is taken, and a tagger at a stirrer it can't hit (tag-back
  immunity). They miss `botSkillMiss` (15%) of timing checks by pressing early, so failures happen in bot matches.
- Not covered by a scenario yet: a dropped herb going back to a source that isn't full, and the match ending because no survivors are left
  (bots never get there in 12 minutes).

- [x] `tables/herbs.table` (6 herbs). `HerbSource` scene object (herb, stock, respawn); gather by holding interact, progress kept per source, only needed herbs.
- [x] Dropped herbs (`Pool`): dropped on swap, picked up only by those who need them, back to the source after `droppedHerbLife`.
- [x] `Cauldron` scene object: one user, needs all 3 herbs, personal progress (`stirTime`), reset on swap.
- [x] Timing check in `sim/`: start tick from `Pcg32`, needle position from ticks since start, the `skill` press on a tick decides success; fail pauses progress, `CauldronFail` event (map-wide sound).
- [x] Interference: body push out of range stops stirring; a hit stops it; kick (hold interact 1 s) → stop, `kickPenalty`, `kickLockout`.
- [x] Escape: `Escaped` event, role becomes escaped; statue look choice from `tables/statues.table` (3 random, `statueChoiceTime`, first on timeout) as a confirmed command; statue pawn: invulnerable, slow, light, blocks.
- [x] Bots (temporary): survivors gather, pick up dropped herbs they need, stir, and hit the timing check `botReaction` into the zone.
- [x] Scenarios: `herb_rules` (gather progress, stock, refill timer, drop, pickup filter), `cauldron_rules` (one user, kick, personal progress kept, fail pause), `escape_rules` (escape tick, statue choice timeout, results score); M1 scenarios re-baselined.
- [x] Graybox: six sources and three cauldrons placed; HUD herb slots, cauldron progress, timing check bar, statue choice popup; sources, cauldrons (light pillar while stirred, lid while locked) and dropped herbs drawn as boxes.

## M3. Map objects

Done 2026-12-08 (one commit). In a 12-minute graybox bot match (seed 7): 111 vaults, 17 cabinet catches, all three barriers raised and
broken, 1 escape, 66 swaps (51 downs). Hiding is a big gamble as designed, maybe too big with bots: check catches in M5's balance pass.
- Scene objects `VaultWindow` (not `Window`: that name clashes with `mealkit::Window` in view code), `Cabinet` (door facing) and `Barrier`,
  all axis-aligned areas; the game creates the sill and cabinet bodies, and a raised barrier's body at runtime.
- Vaults and barrier passes are scripted moves without a body (like the downed ghost); once started they finish (a hit or a down lands
  them at once). Hidden survivors are ghosts inside the cabinet: not drawn for anyone, not targetable by attacks, heals, grabs or bots.
- Raising a barrier pushes everyone standing in it out to their side; taggers are also stunned (`PlayerSlot::stunned`, which blocks
  moving, attacking and interacting like the post-swap hold).
- Bots: taggers break a raised barrier between them and their goal, vault windows toward prey, open cabinets they pass (not within
  `botCabinetRecheck`); fleeing survivors hide (`botHideChance`), raise barriers with the tagger across, pass raised ones on its side,
  vault windows with the tagger on their side; any survivor passes a raised barrier on its way. Started cabinet, raise and break holds
  are kept to the end, and crossing makes a bot decide again.
- `scenes/tests/one_cauldron.scene` stays the M2 graybox so the M2 scenarios don't move with the graybox (they now use seed 8).
- Not covered by a scenario: a barrier stunning a tagger (no bot match got one yet).

- [x] `VaultWindow` scene object: vault as a scripted move across (fast while running and loud, slow walking; tagger time), one user at a time.
- [x] `Cabinet` scene object: enter/exit times, hidden flag; tagger opening it with a survivor inside → instant swap.
- [x] `Barrier` scene object: raise (stuns a tagger in the area), survivors pass through, taggers break it, single use.
- [x] Events for each (`Vault`/`VaultEnd`, `CabinetEnter`/`Hide`/`Leave`/`OpenStart`/`Open`, `BarrierRaise`/`Stun`/`Pass`/`BreakStart`/`Break`, `StunEnd`).
- [x] Bots use windows and barriers when chased; tagger bots open cabinets they pass; survivors hide sometimes.
- [x] Scenarios: `window_rules`, `cabinet_rules` (catch swaps regardless of state), `barrier_rules`; M1/M2 scenarios re-baselined.
- [x] Graybox: three hall walls with a window and a barrier gap each (one wall has only a window), six cabinets; drawn as boxes (open door, glowing wall, floor rune).

## M4. Information, perks and abilities

Done 2026-12-08 (one commit).
- Perks are rows of `tables/perks.table` (slot kind, effect, two amounts, two times, exhausts); a loadout perk of the wrong kind becomes the
  first of its kind, bots pick one of each kind at random. Tagger perks follow the player and work only while they are a tagger; Sealing
  Sill and Boil Over act when *any* tagger has them. Herb Sense is view-only (beacons over the sources of my missing herbs).
- Ability numbers are columns of `sets.table` (`abilityRange/Size/Time/Amount`). Firewall is a static box turned to the tagger's aim
  (pushes people out like a barrier), Frost Field a radius, Blink a ray that stops before walls and bodies, Vine Snare a projectile
  rooting the first survivor in reach (`PlayerSlot::rooted`: no moving).
- Footprints are a `Pool` with a per-footprint life (Lightweight); Hunter's Eye stretches the life for that tagger's view, and the pool
  keeps a footprint until the longest eye in play stops seeing it. Exhaustion is a tick counter that doesn't run down while running.
- Scenarios: instead of one per perk on the cage with scripted inputs (no input recordings for bot-driven seats), two graybox test maps
  pin every seat's loadout with the new `TestLoadout` object (`perks_a`: Quick Hands, Sealing Sill, Dash, Leap, Shadow Step, Dead Hard,
  all four abilities; `perks_b`: Boil Over, Hunter's Eye, Breakfall (corner platform raised to 2.5 m), Shadow Step, Lightweight,
  Steady Hands, all four abilities). Each checks the first trigger's numbers against DESIGN.md.
- The base rule scenarios now run on maps whose seats are `plain` (fixed set, no perks, no ability): cage, rules, one_cauldron and
  `scenes/tests/plain.scene` (the graybox), so perk and ability work no longer moves them. They were re-baselined once
  (one_cauldron: seed 16).
- Fixed on the way: starting taggers were capped by the random pool, not by all survivors (a map forcing everyone else to start as a
  survivor got one tagger); bots heading straight at a close target now check the line of sight (one stood against a wall for 12 minutes).

- [x] Terror radius check in `sim/` (for bots and perks); footprints as a `Pool` of positions left by running survivors with a lifetime.
- [x] Exhaustion state shared by the exhaustion perks.
- [x] `tables/perks.table` (kind, role, values) and the 12 perks: Quick Hands, Sealing Sill, Boil Over, Hunter's Eye; Dash, Breakfall, Leap, Shadow Step; Lightweight, Dead Hard, Herb Sense, Steady Hands.
- [x] The 4 tagger abilities (Firewall, Frost Field, Blink, Vine Snare) on the `ability` action, values in `sets.table`.
- [x] Scenarios: `perks_a`, `perks_b` (every perk but view-only Herb Sense, every ability); base rule scenarios on plain test seats.
- [x] Bots: random perks, one rule per ability, Dead Hard when a tagger is in reach, Shadow Step when fleeing; HUD ability cooldown,
  exhaustion, active perks, terror bar; footprints (taggers only), firewalls, frost fields, vines, sealed windows, revealed cauldrons drawn.

## M5. Bots v2

Bots v2 done 2026-12-08 (one commit); the balance check below is still open. In 12-minute bot matches (graybox seeds 3 and 7) about
one survivor escapes and taggers make 60-70 swaps, as in M3/M4.
- Taggers chase only survivors they can see (`botSight`, a ray: not through walls). With nobody in sight they go to a cauldron being
  stirred within `botHearRadius`, one that blew up within `botHearTime` (`CauldronSpot::failedAt`, heard map-wide) or one Boil Over
  reveals (`Investigate`), else the freshest footprint they can see within `botTrackRadius` (`Track`), else wander and open cabinets.
- Survivors flee a tagger within `botFleeRadius`, or one inside the terror radius that they can see coming their way (facing within
  60 degrees); fleeing from any tagger seen in the 24 m radius kept them from ever gathering (escapes fell to zero).
- Statues `Block`: stand `botStatueAhead` in front of the nearest tagger within `botStatueRadius`, along where it looks.
- Debug UI (F1): each bot-driven seat shows its task, target, goal and path progress; `navDebug` draws the paths.
- Herbs nearest-first, cauldrons, windows, barriers, healing, hiding, the ability rules and the timing-check miss rate (`botSkillMiss`)
  came with M2-M4.
- Scenario values moved with the bots again; `tests/regen/` now finds the events and rewrites the plain-map, one-cauldron and perk
  scenarios (one_cauldron: seed 3, plain map: seed 8, perks_a: seed 2, perks_b: seed 1).

- [x] Tagger: chase visible survivors, follow footprints, grab the downed, open cabinets, go to cauldrons heard stirring or failing, use the ability with one rule each.
- [x] Survivor: herbs in nearest-first order, cauldron, flee inside the terror radius, windows and barriers, heal nearby downed, hide in cabinets sometimes, miss timing checks at a tunable rate.
- [x] Statue: move in front of nearby taggers.
- [x] Bot debug view (goal, path, current herb target) in the debug UI.
- [x] Balance check (2026-12-10, `scenes/academy.scene`, seeds 1..20, 10-minute match): median escapes **3.0** (mean 2.85, range 1..4; 20/20 matches had ≥1 escape; first escape median **116.2 s**), median swaps **49.5** (mean 49.85, range 30..71; median hits 97.0, downs 44.5, cabinet catches 6.5).

---

## DbD overhaul (`docs/DBD_OVERHAUL.md`, started 2026-12-08)

Done 2026-12-08 (one commit each): the details and what was left out are in the progress table of that document.
- [x] 1 Camera values: over the shoulder 3.2 m, wheel zoom off (`ViewTuning`).
- [x] 2 Mouse held at the window center (engine `platform`: Win32 `ClipCursor` 1x1, X11 warp); the click that recaptures after Alt+Tab is dropped. Linux compiled only.
- [x] 3 Timing check: warning, slower needle, later zone, great hit.
- [x] 4 DbD keys: LMB work or attack, Space quick actions and timing check, E perk, Shift run (walk by default; bots always run).
- [x] 5 Interaction prompts (`sim/Interact.h`) and a floor ring on the target.
- [x] 6 Perk selection in the lobby, saved as the next loadout.
- [x] 7 HUD layout like DbD, event feed, transient role banner.
- [x] 8 `art/blender/import_pack.py` (target heights, triangle budget, clip filter, mesh drop, glTF export, optional palette atlas) and `art/atlas/palette.png`.
- [x] 9 Shoulder offset camera, tagger camera profile, and the eight KayKit set forms on one shared rig (`sets.table` model columns, `kaykit.anim`); credits in `ASSETS.md`.
- [x] Props: `window.glb`, `cabinet.glb`, `barrier.glb`, `barrier_scroll.glb`, `cauldron.glb`, `herb_source.glb`, and `herb_*.glb` (`make_object_props.py`) are modeled and drawn in `drawMapObjects` / `drawPickups`.
- [x] Characters (superseded 2026-12-09): the player-color waist sash was removed, and `Draw.cpp` now draws floating capsule characters (`capsule/` + `prop_*.glb`) and per-set tagger `monster/` parts (`sets.table` `taggerScale`, falling back to `forms/`). Remaining character polish moves to M8 / `IMPROVEMENTS_2026-12-09c/03_CHARACTER.md`.
- [x] Perk icon grid and icons (`assets/ui/icons/perk_*.png`, `lobby.ui`).
- [ ] Lobby 3D stage (`scenes/lobby.scene`) and results screen in the DbD structure (`results.ui` still uses rank/score rows).
- [ ] Prompt target chosen with the camera direction (cos > 0.5) in the same function the systems use; outline highlight when models exist (`Vfx.cpp` currently draws a soft glow highlight).
- [x] Timing check ring & swap slide (superseded 2026-12-09): timing check needle was replaced by the 2D cauldron reverse-stirring stage (`cauldronStage` in `hud.ui`), and the split status list by the fixed-order 8-seat top portrait bar (`bar`).
- [ ] Re-tune `footprintLife` and the bots' walk/run split after playtests (walking is the default now).

## M6. Loadout, HUD and screens (Deadlock layout)

The layout was shifted to the DbD-style screen and later 1st/2nd improvements (`IMPROVEMENTS_2026-12-09.md`, `IMPROVEMENTS_2026-12-09b.md`).

- [x] Lobby / loadout screen: 8 set cards, 3 perk slots, last choice saved in `SaveData` (`lobby.ui`; player color was removed in 1st improvements).
- [x] Top portrait bar: 8 seats in slot order with portraits, state icons, and herb slots (`hud.ui` `bar`; match clock removed in 1st improvements).
- [x] Ability & perk bar: perk diamonds with radial cooldown pie (`cd_*.png`), exhaustion gauge, ability cooldown, and cauldron progress (`hud.ui` `perkRow`).
- [x] Interaction prompt/hold bar and 2D cauldron reverse-stirring stage (`cauldronStage` in `hud.ui`).
- [x] Statue choice popup (`hud.ui`) and banners.
- [x] All text in `assets/strings/ko.txt` and `assets/strings/en.txt` (checked at build time).
- [ ] World markers: `fillWorldMarks` currently shows loud noise notifications (`fillNoises`) only — still missing markers for my herb sources with stock, cauldrons (in use / kicked), dropped herbs I need, and pings (`ping` action, confirmed command).
- [ ] Results screen with escape order, escape times, and personal stats (`results.ui` still uses rank/score rows).
- [ ] `SaveData`: add escapes, fastest escape (overall and per set), and tagger stats (currently saves `matchesStarted`, `lobbyChoice`, `perkTagger`, `perkMobility`, `perkWildcard`, `playerName`).

## M7. Game feel

Graybox art still; a muted video of a match reads clearly.

- [x] Hit (`game.feedback` `Hit.local`/`HitVictim`, `Juice.cpp`, `Vfx.cpp`): hit stop for both, flash, ragdoll knockback + speed lines/embers.
- [ ] Tagger attack wipe pose during post-hit slowdown.
- [x] Downed (`Draw.cpp` `drawRagdollFigure`, `Vfx.cpp`): ragdoll fall/crawl, orbiting stars/bird, recovery stand-up pop.
- [x] Swap (`Vfx.cpp` `sinceTransform`, `Juice.cpp`): smoke transform + aura flash, swap light, FOV kick.
- [x] Cauldron (`Draw.cpp`, `hud.ui` `cauldronStage`, `game.feedback`): light pillar, 2D liquid color + bubbles, fail smoke/shake, kick recoil.
- [x] Escape flash (`Escaped.local` gold screen flash, `Escaped` stars/shake); [ ] swirl-into-statue transform on the pawn.
- [x] Barrier raise overshoot/flash and stun, window vault stretch, cabinet door ajar/glow and slam feedback (`Draw.cpp`, `game.feedback`).
- [x] Tagger-only glowing rune footprints (`Vfx.cpp` raycast + fade); survivor-only pulsing heart icon + red terror vignette (`hud.ui` `heart`/`terror`) + music tension (`GameSession.cpp`).
- [ ] Survivor-only heartbeat audio tied to terror distance.

## M8. Art direction and characters (magic fantasy)

- [x] Style sheet (`docs/ART_DIRECTION.md`, `art/ui/art_direction.html`): palette (crimson/purple tagger, teal survivor, gold escaped), ink and glass UI, shape language.
- [ ] 8 character models (4 sets × tagger and survivor forms) finalized to art direction (currently floating `capsule/` + `monster/` placeholders and KayKit `forms/` fallback).
- [ ] Animations: idle, run, walk, crouch, crawl (downed), attack/lunge, wipe, vault, stir, gather, heal, ability per set.
- [x] Props: 6 herb sources + herbs (`herb_*.glb`), cauldron, window, cabinet, barrier, 5 decorative/playable statue looks (`statues.table`).
- [x] UI art: portraits (`assets/ui/portraits/`), 12 perk icons (`perk_*.png`), radial cooldown pies (`cd_*.png`), mouse prompt icons (`mouse_*.png`), cauldron stage art (`assets/ui/cauldron/`).
- [ ] Sounds: terror heartbeat, cauldron bubbles and fail blast, vaults, cabinet, barrier, swap, escape; music with a tension parameter from the nearest tagger (swamp ambience clips exist; chase/explore music and bespoke SFX still open or in progress).
- [ ] Benchmark with 8 characters + all effects.

## M9. Map 1: Moonmire (swamp)

- Decided 2026-12-10: the swamp map replaces the academy as map 1 (`docs/VISUAL_OVERHAUL_2026-12-10/`, plan `art/maps/moonmire_draft.html`).
- [x] 2026-12-14 built (`docs/VISUAL_OVERHAUL_2026-12-10/07_EXECUTION_2026-12-14.md`): one heightmap terrain with the layered terrain material and height fog (MkRender), the asset pack batch 1 (25 models, `art/swamp/`), `art/maps/make_moonmire.py` writes the scene, terrain, splat and scatter; it is the start scene.
- [ ] Left (07 §6.3): commit the engine side (MkRender, modules), shadow cost (8.4 ms vs 8 ms budget), bot heals (4 vs 109: survivors spread wider than botHealRadius), swamp window/barrier looks, camera in tight spaces, a human playtest. The academy items below are kept for a later map 2 rebuilt with the swamp kit.

### Former map 1: Magic Academy at Night (now map 2 candidate)

- [ ] Layout: graybox built 2026-12-08 as `assets/scenes/academy.scene`, written by `art/maps/make_academy_scene.py` from the plan in `art/maps/academy_draft.html` (64 m, cloister ring, tower roof +6 m, basement -3 m). Bot matches (8 seeds): 3.6 of 6 escape, first escape median 3.3 min (graybox: 2.1, 3.7 min); grabs are rare (0-4 per match). Left: make it the start scene after a human playtest, tune the first escape toward 5-8 min, then art.
- [x] Looks pass 2026-12-09 (all from `art/maps/make_academy_scene.py`, models by Forma in `assets/models/props/`): 4 m stone floor tiles tinted per room, plinth and cornice on every wall, lintels over doors/windows/barriers, window sill, cabinet, barrier lattice, herb source and herbs, shelves, tables, graves, four statue looks, barrels, crates, telescope, candles with lights, moon and star models, gradient sky, grain. Coplanar faces are grown by 4 mm steps (`unstick`) and the window/barrier models are `sillProud` thicker than the wall: no z-fighting. Camera lowered (height 1.25, pitch 5). The HDRI sky was dropped: the engine's baked sky showed one dark line per source row, even with a constant-colour .hdr (engine bug to look at).
- [x] Looks pass 2 2026-12-09: tower model (banded stone, windows on the S and E faces), fountain curbs and a tiered bowl with a jet, barrier lattice, HDRI night sky back (the stripes were a stale MkRender binary, not the bake), trims that share no plane (unstick step 1 cm, trims 2 cm apart per axis), camera lower (height 0.95, distance 2.5, pitch 0) and a spring arm that keeps its direction when a wall shortens it to nothing (module-camera fix, not yet committed or tagged), a soft fill light above the camera for the followed character, minimap (`art/ui/make_minimap.py`, `HudVm.mapDots`) and mouse button pictures on the prompts (`art/ui/make_mouse_icons.py`).
- [ ] Looks left: hedges and greenhouse glass are still boxes; characters are still the KayKit forms (only better lit); (the barrier is now translucent magic: glTF alphaMode BLEND → MkRender `kMaterialBlend`, PSMagic; the MkRender and asset/render module changes are uncommitted).
- [ ] Windows, cabinets and barriers placed for loops between rooms; statue decorations in every hall so escaped players can blend in.
- [ ] Atmosphere: moonlight, floating candles (view-side lights), glowing herbs (emissive), cool LUT.

## M10. Screens polish

- [ ] Title and menu scene in the academy with bots playing.
- [ ] Lobby stage with the chosen set's two forms side by side.
- [ ] Results: escaped players as their statues on a podium, the rest sitting below.
- [ ] Transitions and the match start countdown.

## M11. Ship

- [ ] Balance pass with recorded bot matches (match length, state timers, herb stock, cauldron time, perk values).
- [ ] Network: 8 players in `mp_test` with lag/jitter/loss.
- [ ] Performance: `--benchmark` on the map on this machine, trim particles/lights to budget.
- [ ] `build.bat Export`, `check_layout.ps1`, run the exported build here.
- [ ] Store/readme text, screenshots and a short gameplay clip captured from the game.

---

## Later candidates

- More maps (Witch's Forest, Ruined Castle), more sets and perks.
- Joining mid-match as a spectator for the next match (engine late join exists).
- Engine v1.x (see `ENGINE_NOTES.md`): shared squash-and-stretch / spring helper, decals for footprints, event lights in the feedback table.
