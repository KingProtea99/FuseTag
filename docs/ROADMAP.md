# FuseTag roadmap

Order of work for the first shippable version of **rules v3** (asymmetric tag: 2 taggers, 6 survivors, shared cauldrons → exits → statue, role swaps). Rules are `docs/DESIGN.md` with `docs/RULES_V3.md` on top (v3 removed herbs, healing others, cabinets and survivor kicks); engine problems found on the way go in `docs/ENGINE_NOTES.md`. Only work an agent can build and check without a person is listed here: what needs real players, other PCs, minimum spec hardware or a clean PC is in `docs/ROADMAP_HUMAN.md`.

The fuse version (rewritten 2026-12-07) is in git history up to `efaccfe`. Its finished parts that v2 keeps are listed under M0.

## How to work

- **Done means**: `build.bat` OK, `mp_test.ps1 -Clients 3 -Ticks 900` PASS (and `-Headless -Clients 3 -Ticks 3000` for rule changes), scenario tests in `tests/` pass, `tests/check_replays.ps1` says `REPLAY ok` for every `replays/*.rec` (re-record on purpose changes), and a screen capture checked by eye. A milestone is done when all its items are and a short play session with bots feels right.
- **Commits**: one local commit per item. Changing `sim/`, tuning, scenes or tables changes replays and scenarios: re-record and update them in the same commit.
- **Where things go** (engine `docs/CODING_MODEL.md` "Where to put numbers"):
  - Rules and anything that decides who wins → `sim/` + `Tuning` (`assets/game.tuning`). Deterministic, in the content hash.
  - Rows of the same shape (character sets, perks, statue looks) → tables in `source/sim/Tables.h` + `assets/tables/`.
  - Per-map values (cauldrons, exits, hatches, windows, barriers) → scene objects (`sim/Objects.h`).
  - **All game feel and visuals** → `view/` + `ViewTuning` (`assets/view.tuning`) or `assets/game.feedback`. The simulation only reports *what happened* through `world.events`; it never waits on an animation.
  - Anything bots or perks read (footprints, cauldron noise, terror radius checks, crows) lives in `sim/`, even if only one role sees it on screen.
- **Hidden information** is a rendering rule only (lockstep shares all state): footprints shown only to taggers, Brew Sense, statue disguise. Accepted; noted in `ENGINE_NOTES.md`.
- **The engine is treated as frozen for this game** (fix-only since v0.9; the engine itself stays a 0.x beta with no planned 1.0, engine `docs/DECISIONS.md` 2026-11-23). Game feel is built in `view/` with what the renderer already exposes (feedback table, `render::instanceFlash`, view-side `PointLight`s, instance transforms, material rim/emissive/dissolve, Toon + outline, post, camera fov). Generally useful finds go in `ENGINE_NOTES.md` as v1.x candidates.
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

## M1. Rules v2 core on the graybox (done 2026-12-08, still the base of v3)

Goal: 8 capsules (2 taggers, 6 survivors, players + bots) where taggers hit, down and grab survivors and roles swap.

- [x] Fuse version removed (`Fuse`, `Items`, `Props`, `Hide`, items table, bombs/crates/bushes); no jump or stamina sprint (walk by default, `crouch` leaves no footprints or noise).
- [x] State: `PlayerSlot` (`role` tagger/survivor/escaped, `health` healthy/vulnerable/downed, recovery timer, set, perk ids, attack and ability cooldowns, escape order/tick), `Tuning` keys of `DESIGN.md`, `Loadout` (set + 3 perks, bots random with `Pcg32`), `tables/sets.table`.
- [x] Systems, one file each: `Attack.cpp` (melee, lunge, hit/miss cooldowns, hit boost, `tagBackImmunity`), `Health.cpp` (healthy → vulnerable → downed, recovery timers reset by a hit, downed crawl), `Tag.cpp` (hold interact 1 s next to a downed survivor → swap: forms, Healthy, boosts, immunity, ability reset), `Match.cpp` (10-minute timer, endgame shortening at ≤ 2 survivors, `MatchFlow`).
- [x] Downed survivors are ghost pawns (no physics body, `moveGhost` rays) because collision filters can't change at runtime (`ENGINE_NOTES.md`); all other pawns block each other.
- [x] Events: `Attack`, `Miss`, `Hit`, `Downed`, `Recovered`, `GrabStart`/`GrabCancel`, `Swap`, `NewTagger`, `EndgameStart`, `MatchEnd`.
- [x] Scenarios: `attack_rules`, `swap_rules` (cage), `health_rules` (timers; v3: nobody heals anyone else), `round_flow`, `rule_rows`; replay and `mp_test` with lag.
- Removed by v3 (2026-12-14): healing other survivors (`healRange`, `healMultiplier`, `HealStart`/`HealEnd`, the bots' heal task). A survivor's own recovery is time only (Second Wind speeds it up). The M1 bot balance note "nobody recovers by the timer" is moot until the v3 balance pass (M11).

## M2. Cauldrons, exits, escape (v3; v2 had herbs)

Goal: survivors can win. Rules v3 (`docs/RULES_V3.md`, implemented 2026-12-14): a shared goal of `cauldronsNeeded` (5 of the map's 7) cauldrons, then power to the exits, then one survivor walks out alone.

- [x] `Cauldron` scene object, one user at a time; progress lives **on the cauldron** (any survivor continues it, it stays when they leave), `brewTime` 70 s alone. The reverse-stirring timing check (`skillCheck*` keys, great hit bonus, a fail pauses progress with a map-wide `CauldronFail` noise). A finished cauldron gets a light pillar and is done. Interference: body push out of range, a hit, and the tagger-only kick (hold Space `kickTime`: `kickPenalty` 15% of progress, `kickLockout`).
- [x] `ExitGate` (closed = wall; once powered a survivor holds the primary button `gateOpenTime` 15 s, progress stays), `collapseTime` (first opened gate cuts the rest of the match to 120 s), `EscapeHatch` (one random candidate; opens at `hatchSurvivors` or fewer survivors left, Space to escape). Walking into an open gate = `Escaped`.
- [x] Escape: role becomes escaped, escape order and tick kept for results, statue look from `tables/statues.table` (3 random, `statueChoiceTime`, first on timeout, confirmed command `StatueChoice`); a statue is invulnerable, slow, light (`statueMass`), blocks and can be pushed.
- [x] Crows (`Crows.cpp`): idle survivors attract crows at 30/45/60 s; stage 3 shows them to the taggers (bots too); `crowMoveDistance` and meaningful actions reset it.
- [x] Events: `StirStart`/`StirStop`, `SkillCheck`/`SkillHit`/`SkillGreat`, `CauldronFail`, `CauldronDone`, `KickStart`/`KickStop`/`Kicked`, `GatesPowered`, `GateOpenStart`/`Stop`/`Opened`, `CollapseStart`, `HatchOpened`, `Escaped`, `StatueChosen`, `Crows`.
- [x] Scenarios: `cauldron_rules` (one user, shared progress, fail pause), `kick_rules`, `escape_rules` (escape tick, statue choice timeout), `decor_statues`; `scenes/tests/one_cauldron.scene` is the small map for them.
- Removed by v3: herbs (`herbs.table`, `HerbSource`, dropped herbs, the herb missions), personal cauldron progress, survivor kicks, `herb_rules`.

## M3. Map objects (windows, barriers)

Done 2026-12-08; cabinets were removed by v3 (hiding stalled shared progress).

- [x] `VaultWindow` (not `Window`: clashes with `mealkit::Window` in view code): scripted vault across without a body (fast when running and loud, slow walking, tagger time), one user at a time; a streak of vaults blocks the window for a while (`windowBlock*`), `LoudNoise` and `WindowBlocked` events.
- [x] `Barrier`: raise (pushes everyone inside out, stuns a tagger in the area `barrierStun`), survivors pass through, taggers break it (single use). Scripted moves finish once started (a hit or a down lands them at once).
- [x] Events: `Vault`/`VaultEnd`, `BarrierRaise`/`BarrierStun`/`BarrierPass`/`BarrierBreakStart`/`BarrierBreak`, `StunEnd`, `WindowSealed`, `LoudNoise`, `WindowBlocked`.
- [x] Scenarios: `window_rules`, `barrier_rules`. Not covered: a barrier stunning a tagger in a bot match.
- Removed by v3: `Cabinet` (enter/exit/open, catch swaps), `CabinetEnter`/`Hide`/`Leave`/`OpenStart`/`Open`, `cabinet_rules`, the bots' hiding.

## M4. Information, perks and abilities

Done 2026-12-08; grew since.

- [x] `tables/perks.table`: 24 perks in three slot kinds. Tagger (8): Quick Hands, Sealing Sill, Boil Over, Hunter's Eye, Predator Ear, Soft Step, Pursuer, Ominous Aura. Mobility (5): Dash, Breakfall, Leap, Shadow Step, Trickster. Wildcard (11): Lightweight, Dead Hard, Brew Sense, Steady Hands, Hush, Premonition, Second Wind, Unbreakable, Quiet Brew, Last Breath, Dark Affinity. A perk of the wrong kind becomes the first of its kind; tagger perks work only while the player is a tagger. v3 changed Quick Hands (kick time), Herb Sense → Brew Sense, Camaraderie → Second Wind, Quiet Pouch → Quiet Brew, Ominous Aura (the survivor at a cauldron past `amount` progress).
- [x] 8 sets with abilities in `sets.table` (`abilityRange/Size/Time/Amount`): Firewall, Frost Field, Blink, Vine Snare, Gust, Decoy, Toll, Seal Note, on the `ability` action.
- [x] Terror radius lookup (bots, HUD, heartbeat), footprints as a `Pool` with per-footprint life (Lightweight, Hunter's Eye), exhaustion shared by the exhaustion perks, bloodlust, `Push` (survivors shove survivors and statues), fall stun, water.
- [x] Scenarios: `perks_a`, `perks_b` on test maps whose seats are pinned by `TestLoadout`; base rule scenarios run on `plain` seats (fixed set, no perks, no ability) so perk work doesn't move them.
- [ ] Check that every perk row has a scenario trigger (the table has grown past the 12 that `perks_a`/`perks_b` were written for).
- [x] `perk.last_breath.desc` (ko, en) said gathering and healing; fixed 2026-12-17 to stirring, opening gates and own recovery (`hasteTick`).

## M5. Bots v3

Bots v2 done 2026-12-08; adapted to v3 2026-12-14 (`Bots.cpp` header lists every rule).

- [x] Tagger: chases survivors it sees (`botSight`, a ray) or that crows give away; with nobody in sight goes to a cauldron being stirred (`botHearRadius`), one that failed a check (`botHearTime`) or one Boil Over reveals, else the freshest footprint (`botTrackRadius`), else wanders; grabs the nearest downed; kicks a cauldron with progress (`botKickRadius`) when nobody is in sight; breaks barriers and vaults windows toward prey; one ability rule per set.
- [x] Survivor: flees inside `botFleeRadius` or a visible tagger coming its way inside the terror radius; else leaves through an open gate, opens a powered gate, takes the open hatch, stirs the nearest free cauldron (hits the check `botReaction` after the flip, misses `botSkillMiss`), else wanders; raises barriers and vaults windows when chased; Dead Hard when a tagger is in reach. Bots never push.
- [x] Statues block the nearest tagger (`botStatueRadius`, `botStatueAhead`); downed bots crawl away.
- [x] Debug UI (F1) shows each bot seat's task, target, goal and path; `navDebug` draws the paths. `tests/regen/` rewrites the scenario values that move with the bots.
- [x] `tests/balance/sweep.py`: headless matches over seeds and tuning values (never edits `game.tuning`).
- [x] v3 baseline (2026-12-17, `sweep.py --seeds 24 --scene moonmire --seconds 700`, defaults): 100% of matches have an escape, mean **4.58 of 6 survivors escape**, all 5 cauldrons done every time, hits 34.9, swaps 15.6, length 416 s, 88% end on the timer. Bots favour survivors strongly (they never push and the taggers only chase what they see). The 2026-12-10 numbers (academy, v2) are obsolete.
  Sensitivity (24 seeds each; mean escapes / any-escape%): `taggerCount` 2 → 4.58/100, 3 → 3.04/79, 4 → 0.71/25; `brewTime` 70 → 4.58, 100 → 4.38/96, 140 → 3.67/83; `cauldronsNeeded` 5 → 4.58, 6 → 3.46/75, 7 → 2.92/58; `collapseTime` 60/120/180 → 4.12/4.58/4.75 (length 363/416/468 s); `gateOpenTime` 15 → 25 barely moves escapes (4.54). No target escape rate is written down yet: pick one, then tune (`assets/game.tuning` is untouched).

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
- [x] Props: `window.glb`, `barrier.glb`, `barrier_scroll.glb`, `cauldron.glb` (`make_object_props.py`) are modeled and drawn in `drawMapObjects`. (`cabinet.glb`, `herb_source.glb`, `herb_*.glb` stay in the pack but v3 no longer uses them.)
- [x] Characters (superseded 2026-12-09): the player-color waist sash was removed, and `Draw.cpp` now draws floating capsule characters (`capsule/` + `prop_*.glb`) and per-set tagger `monster/` parts (`sets.table` `taggerScale`, falling back to `forms/`). Remaining character polish moves to M8 / `IMPROVEMENTS_2026-12-09c/03_CHARACTER.md`.
- [x] Perk icon grid and icons (`assets/ui/icons/perk_*.png`, `lobby.ui`).
- [ ] Lobby 3D stage (`scenes/lobby.scene`) and results screen in the DbD structure (`results.ui` still uses rank/score rows).
- [ ] Prompt target chosen with the camera direction (cos > 0.5) in the same function the systems use; outline highlight when models exist (`Vfx.cpp` currently draws a soft glow highlight).
- [x] Timing check ring & swap slide (superseded 2026-12-09): timing check needle was replaced by the 2D cauldron reverse-stirring stage (`cauldronStage` in `hud.ui`), and the split status list by the fixed-order 8-seat top portrait bar (`bar`).
- [ ] Re-tune `footprintLife` and the bots' walk/run split after playtests (walking is the default now).

## M6. Loadout, HUD and screens (DbD-style layout)

The layout follows the DbD overhaul and `IMPROVEMENTS_2026-12-09*.md`.

- [x] Lobby / loadout: 8 set cards, 3 perk slots with icons, last choice saved in `SaveData` (`lobby.ui`; player colors are gone: nickname and portrait tell people apart).
- [x] Top portrait bar: 8 seats in slot order with portraits and health/role state icons (`hud.ui` `bar`; herb slots and the match clock are gone).
- [x] Perk diamonds with radial cooldown pies, exhaustion gauge, ability cooldown, cauldron progress (`perkRow`); interaction prompt with hold bar; the 2D cauldron reverse-stirring stage (`cauldronStage`); statue choice popup and banners; crows warning (`hud.crows`).
- [x] All player text in `assets/strings/ko.txt` and `en.txt` (checked at build time).
- [ ] World markers: `fillWorldMarks` only shows loud-noise notifications (`fillNoises`). Missing: cauldrons (free / in use / kicked / done), powered gates and the open hatch, and pings (`ping` action, confirmed command). Dropped herbs and herb sources no longer exist.
- [ ] Results screen with escape order, escape times and personal stats (`results.ui` still has rank/score rows).
- [ ] `SaveData`: add escapes, fastest escape (overall and per set) and tagger stats (it saves `matchesStarted`, `lobbyChoice`, `perkTagger`, `perkMobility`, `perkWildcard`, `playerName`; the perk indices still assume 4 per slot, the table has 8, 5 and 11).

## M7. Game feel

Graybox art still; a muted video of a match reads clearly.

- [x] Hit (`game.feedback` `Hit.local`/`HitVictim`, `Juice.cpp`, `Vfx.cpp`): hit stop for both, flash, ragdoll knockback + speed lines/embers.
- [ ] Tagger attack wipe pose during post-hit slowdown.
- [x] Downed (`Draw.cpp` `drawRagdollFigure`, `Vfx.cpp`): ragdoll fall/crawl, orbiting stars/bird, recovery stand-up pop.
- [x] Swap (`Vfx.cpp` `sinceTransform`, `Juice.cpp`): smoke transform + aura flash, swap light, FOV kick.
- [x] Cauldron (`Draw.cpp`, `hud.ui` `cauldronStage`, `game.feedback`): light pillar, 2D liquid color + bubbles, fail smoke/shake, kick recoil.
- [x] Escape flash (`Escaped.local` gold screen flash, `Escaped` stars/shake); [ ] swirl-into-statue transform on the pawn.
- [x] Barrier raise overshoot/flash and stun, window vault stretch (`Draw.cpp`, `game.feedback`; the cabinet door feedback is unused since v3).
- [x] Tagger-only glowing rune footprints (`Vfx.cpp` raycast + fade); survivor-only pulsing heart icon + red terror vignette (`hud.ui` `heart`/`terror`) + music tension (`GameSession.cpp`).
- [ ] Survivor-only heartbeat audio tied to terror distance.

## M8. Art direction and characters (magic fantasy)

- [x] Style sheet (`docs/ART_DIRECTION.md`, `art/ui/art_direction.html`): palette (crimson/purple tagger, teal survivor, gold escaped), ink and glass UI, shape language.
- [ ] 8 character models (4 sets × tagger and survivor forms) finalized to art direction (currently floating `capsule/` + `monster/` placeholders and KayKit `forms/` fallback).
- [ ] Animations: idle, run, walk, crouch, crawl (downed), attack/lunge, wipe, vault, stir, gate open, ability per set.
- [x] Props: cauldron, window, barrier, 5 decorative/playable statue looks (`statues.table`); the herb and cabinet models are unused since v3.
- [x] UI art: portraits (`assets/ui/portraits/`), 12 perk icons (`perk_*.png`), radial cooldown pies (`cd_*.png`), mouse prompt icons (`mouse_*.png`), cauldron stage art (`assets/ui/cauldron/`).
- [ ] Sounds: terror heartbeat, cauldron bubbles and fail blast, vaults, barrier, swap, escape; music with a tension parameter from the nearest tagger (swamp ambience clips exist; chase/explore music and bespoke SFX still open or in progress).
- [ ] Benchmark with 8 characters + all effects.

## M9. Map 1: Moonmire (swamp)

- Decided 2026-12-10: the swamp map replaces the academy as map 1 (`docs/VISUAL_OVERHAUL_2026-12-10/`, plan `art/maps/moonmire_draft.html`).
- [x] 2026-12-14 built (`docs/VISUAL_OVERHAUL_2026-12-10/07_EXECUTION_2026-12-14.md`): one heightmap terrain with the layered terrain material and height fog (MkRender), the asset pack batch 1 (25 models, `art/swamp/`), `art/maps/make_moonmire.py` writes the scene, terrain, splat and scatter; it is the start scene.
- [ ] Left (07 §6.3): commit the engine side (MkRender, modules), shadow cost (done 2026-12-17: `shadowDistance 30` in `mealkit.project`, 7.4 → 6.8 ms avg, shadow pass 3.05 → 2.6 ms on Intel MTL/Linux; map size and cascades cost more quality than they save; instance no-shadow flag would need an engine change), (swamp window and barrier looks are done: `assets/models/environment/swamp/swamp_window.glb` and `swamp_barrier.glb`, placed by `art/maps/make_moonmire.py`), camera in tight spaces, a human playtest. The academy items below are kept for a later map 2 rebuilt with the swamp kit.

### Former map 1: Magic Academy at Night (now map 2 candidate)

- [ ] Layout: graybox built 2026-12-08 as `assets/scenes/academy.scene`, written by `art/maps/make_academy_scene.py` from the plan in `art/maps/academy_draft.html` (64 m, cloister ring, tower roof +6 m, basement -3 m). Bot matches (8 seeds): 3.6 of 6 escape, first escape median 3.3 min (graybox: 2.1, 3.7 min); grabs are rare (0-4 per match). Left: make it the start scene after a human playtest, tune the first escape toward 5-8 min, then art.
- [x] Looks pass 2026-12-09 (all from `art/maps/make_academy_scene.py`, models by Forma in `assets/models/props/`): 4 m stone floor tiles tinted per room, plinth and cornice on every wall, lintels over doors/windows/barriers, window sill, cabinet, barrier lattice, herb source and herbs, shelves, tables, graves, four statue looks, barrels, crates, telescope, candles with lights, moon and star models, gradient sky, grain. Coplanar faces are grown by 4 mm steps (`unstick`) and the window/barrier models are `sillProud` thicker than the wall: no z-fighting. Camera lowered (height 1.25, pitch 5). The HDRI sky was dropped: the engine's baked sky showed one dark line per source row, even with a constant-colour .hdr (engine bug to look at).
- [x] Looks pass 2 2026-12-09: tower model (banded stone, windows on the S and E faces), fountain curbs and a tiered bowl with a jet, barrier lattice, HDRI night sky back (the stripes were a stale MkRender binary, not the bake), trims that share no plane (unstick step 1 cm, trims 2 cm apart per axis), camera lower (height 0.95, distance 2.5, pitch 0) and a spring arm that keeps its direction when a wall shortens it to nothing (module-camera fix, not yet committed or tagged), a soft fill light above the camera for the followed character, minimap (`art/ui/make_minimap.py`, `HudVm.mapDots`) and mouse button pictures on the prompts (`art/ui/make_mouse_icons.py`).
- [ ] Looks left: hedges and greenhouse glass are still boxes; characters are still the KayKit forms (only better lit); (the barrier is now translucent magic: glTF alphaMode BLEND → MkRender `kMaterialBlend`, PSMagic; the MkRender and asset/render module changes are uncommitted).
- [ ] Windows and barriers placed for loops between rooms; statue decorations in every hall so escaped players can blend in.
- [ ] Atmosphere: moonlight, floating candles (view-side lights), glowing cauldrons (emissive), cool LUT.

## M10. Screens polish

- [ ] Title and menu scene in the academy with bots playing.
- [ ] Lobby stage with the chosen set's two forms side by side.
- [ ] Results: escaped players as their statues on a podium, the rest sitting below.
- [ ] Transitions and the match start countdown.

## M11. Ship

- [ ] Balance pass with recorded bot matches (match length, state timers, cauldron count and time, perk values).
- [x] Network (2026-12-17, Linux Release headless): 8 players PASS at 900 ticks clean, with `-Lag 80 -Jitter 20 -Loss 2` and with `-Lag 150 -Jitter 50 -Loss 5`; 8 players 3000 ticks with lag PASS; `-Clients 3 -LateJoin` 3000 ticks PASS (5 peers).
- [ ] Performance: `--benchmark` on the map on this machine, trim particles/lights to budget.
- [ ] `build.bat Export`, `check_layout.ps1`, run the exported build here.
- [ ] Store/readme text, screenshots and a short gameplay clip captured from the game.

---

## Later candidates

- More maps (Witch's Forest, Ruined Castle), more sets and perks.
- Joining mid-match as a spectator for the next match (engine late join exists).
- Engine v1.x (see `ENGINE_NOTES.md`): shared squash-and-stretch / spring helper, decals for footprints, event lights in the feedback table.
