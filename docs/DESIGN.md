# FuseTag design

An online asymmetric tag game for 8 players (2 taggers, 6 survivors; bots fill empty seats), magic fantasy, third person. Survivors brew cauldrons together (7 on the map, 5 needed) to power two exit gates, then open one and walk out; whoever escapes wins alone (the last survivor can use the hatch). An escaped survivor becomes a movable statue. A tagger who downs a survivor and grabs them **swaps roles** with them. Escape within 10 minutes (no clock on screen) to win.

Genre references: asymmetric chase-and-survive games (Dead by Daylight and similar) for the rules, Valve's Deadlock for UI layout. The rules, names, numbers and art here are our own. All numbers are first drafts: rule values go in `Tuning` (`assets/game.tuning`), per-map values in scene objects, rows in tables.

Rules v2 replaced the fuse rules on 2026-12-07 (Korean draft with the same content: `docs/RULES_V2.md`). **Rules v3 (2026-12-14, `docs/RULES_V3.md`) override this document** where they differ: herbs, herb missions, healing others and cabinets are gone; shared cauldron progress, exit gates, the collapse, the hatch and crows are new. The sections below still describe v2 for the parts v3 keeps.

> **Checked against the code (2026-12-19):** parts marked **(v2, not in the game)** below are rules `source/sim/` no longer has. `Tuning.h` has no `healRange`, `healMultiplier`, `gatherTime`, `sourceStock`, `stockRespawn`, `droppedHerbLife`, `cabinetEnter` or `cabinetOpen`, and `assets/tables/` has no herb table. v3 values live in `Tuning.h` (`cauldronsNeeded`, `brewTime`, `collapseTime`, `gateOpenTime`, `kickTime`, `kickPenalty`, `hatchSurvivors`).
>
> **Tuning keys (2026-12-19):** the tuning struct is split per system (`source/sim/tuning/<Name>Tuning.h`), so keys are `<group>.<field>` (`cauldron.brewTime`, `match.taggerCount`, `attack.hitCooldown`); the names in the tables below are the field names, and `move.*` and `nav.*` keep their paths. `tests/balance/sweep.py` still takes bare field names.

## Setup

| Item | Value |
|---|---|
| Players | 8 (2 taggers, 6 survivors). Bots fill empty seats |
| Camera | Third-person follow camera for everyone |
| Match | One round of 10 minutes, no time shown (`MatchFlow`, 1 round) |
| Starting taggers | 2 random players (`Pcg32`, match seed) |
| Collision | Taggers, survivors and statues all block each other (no passing through). **Except downed survivors**: they block no one |
| Telling players apart | Sets can be picked more than once, so two players can look the same. There are no player colors: nickname and portrait tell people apart (the top bar, a nickname over the head within 8 m near the middle of the screen). Each set has a survivor form and a tagger form (candle apprentice / wax wraith, scarfed knight / frozen knight, hooded fortune teller / empty hood, bandage healer / mummy); taggers have a purple aura on the floor and rising motes |

Removed from the fuse version: fuse and elimination, item crates and items, `HideSpot` (→ cabinets), knocking over physics props (→ magic barriers). **Bots stay**.

## Loadout (before the match)

Each player picks (sent as a loadout, `source/sim/Loadout.h`):

1. **One character set**: a tagger form + a survivor form. When roles swap, the player turns into the other form of their own set. Duplicates allowed.
2. **One tagger perk**: active only while a tagger.
3. **One mobility perk**: active only while a survivor.
4. **One wildcard perk**: active only while a survivor.

Tagger form: basic attack (left click) + one fixed cooldown ability per set. Survivor form: brews the shared cauldrons and walks out through an exit gate or the hatch (v2: three fixed herbs needed to escape; not in the game).

## Winning and match end

- **Free for all.** Escaping is a confirmed win for that player: through an open exit gate or the hatch since v3 (v2: by stirring a cauldron alone).
- The match ends when no survivors are left (all escaped, or only the 2 taggers remain), or when the 10 minutes run out.
- Everyone who hasn't escaped at the end (the 2 taggers and any survivors left) **loses**.
- **Endgame shortening**: the moment 2 or fewer survivors are left, remaining time is cut to 3 minutes if it is longer.
- Results: escape order, escape time, hits/downs/swaps.

## Survivor states

```
Healthy ──hit──▶ Vulnerable ──hit──▶ Downed ──tagger holds E 1 s──▶ role swap
   ▲                │   ▲               │
   └──── 40 s ──────┘   └──── 20 s ─────┘
```

| State | Rules |
|---|---|
| Healthy | Default |
| Vulnerable | One more hit downs you. After 40 s back to Healthy (a hit restarts the timer) |
| Downed | Crawls very slowly, no interactions, blocks no one. After 20 s stands up as Vulnerable |

- **Healing (v2, not in the game; v3: a survivor recovers by time only, Second Wind speeds it up)**: another survivor holding E next to you makes your recovery timer run 3× faster (downed ≈ 7 s, vulnerable ≈ 13 s). More helpers don't stack past 3×.
- A hit survivor gets 1.5× speed for 2 s.
- (v2, not in the game) The healer stands still while holding E (within `healRange`, 1.5 m). Injured survivors may heal each other.

## Role swap

A swap happens in two ways:

- **Grabbing a downed survivor**: the tagger holds E for 1 s within 1.5 m of a downed survivor. It cancels if the tagger leaves the range, is stunned by a magic barrier, or is pushed away by another survivor's body (or the downed survivor crawls out of range). The tagger can keep moving while holding E, so following a crawler keeps the grab going.
- **Cabinet catch (v2, not in the game: v3 removed cabinets)**: a tagger opens a cabinet with a survivor inside → instant swap, whatever the survivor's state.

On the swap tick:

- **Caught survivor → tagger**: turns into their set's tagger form, held in place for `tagHold` (3 s). The ability cooldown is **reset** every time (usable as soon as `tagHold` ends).
- **Tagger → survivor**: their set's survivor form, **Healthy**, `escapeBoost` (3 s at 1.5× speed), and `tagBackImmunity` (10 s) against the new tagger.
- (v3) Cauldron progress belongs to the cauldron, so a swap leaves it as it is. (v2, not in the game: the caught survivor's herbs dropped on the spot and their personal progress reset to 0.)
- Everyone gets a swap notice (banner + top portraits).

## Tagger basic attack (left click)

- Melee, 2.5 m range, in front of where the tagger looks (`attackArc`: cos of the half angle, 0.5 = 60° each side). Holding the button lunges forward at `lungeSpeed` × tagger speed for up to 0.6 s; the swing hits the first survivor that comes into reach.
- **Hit**: tagger is slowed (`cooldownSpeed`, 0.4×) for 2.5 s; survivor's state drops one step and they get the hit speed boost.
- **Miss**: 1.5 s recovery.
- Statues can't be attacked.

## Movement and information

| Item | Value |
|---|---|
| Survivor run | 4.0 m/s, no stamina (default movement) |
| Survivor walk / crouch | 2.26 / 1.13 m/s: no footprints, no noise |
| Downed crawl | 0.7 m/s |
| Tagger | 4.6 m/s (115% of survivors) |
| Statue | 3.0 m/s, lighter than survivors so it gets pushed |
| Jump | None. Dropping off ledges is allowed |

- **Terror radius**: survivors within 24 m of a tagger hear a heartbeat (magic ward sound), faster and louder when closer.
- **Footprints**: running survivors leave glowing footprints, visible **only to taggers**, gone after 7 s.
- Survivors don't share positions (pings only).

## Herbs and cauldrons (escape)

> **v3 (checked 2026-12-19):** herbs, sources and dropped herbs do not exist any more. Cauldron progress is shared and stays on the cauldron; the goal is `cauldronsNeeded` finished cauldrons, then power to the exits (`docs/RULES_V3.md` 3 and 4). The "Herbs" subsection and the herb bullets of "Cauldrons" below are v2.

### Herbs (v2, not in the game)

- 6 herbs; each survivor form needs a fixed 3. Each herb has a **fixed source** on the map.
- **Gathering**: hold E at a source for 4 s to get one. Stopping keeps that source's gather progress.
- **Stock**: each source holds 3 at once; each one taken comes back 45 s later. Players needing the same herb compete.
- Herbs you don't need can't be gathered; you need one of each.
- Gathering progress belongs to the source, so two survivors gathering at one source add up. Gatherers stand still while holding E (`gatherRange`, 1.6 m).
- **Dropped herbs**: only survivors who need that herb can pick them up (by walking over them, `pickupRange`). Not picked up within 60 s → back to its source's stock. No trading between survivors.

### Cauldrons

- 2–3 per map. **One user at a time**.
- (v2, not in the game) Only a survivor holding all three herbs can stir. Stirring **alone for 14 s** escapes. v3: anyone can stir, `brewTime` (70 s alone) fills the cauldron, and escaping is through an exit gate.
- (v2; v3: progress is on the cauldron and any survivor continues it) **Progress is personal**: it stays when you let go and carries over to any cauldron (reset only by a role swap).
- While stirring, the cauldron shows a light pillar and bubbling sound: the position is given away.
- **Timing check**: every 5–9 s the check is announced (ring and a chime), `skillWarn` (0.6 s) later a needle sweeps (`skillNeedle`, 1.6 s); press Space in the success zone (`skillZone`, 0.26 s, starting 40–85% into the sweep). Presses during the warning are ignored. The first 0.06 s of the zone (`skillGreat`) is a great: +2% progress and a different sound. Pressing early or not at all fails.
  - Fail: explosion sound heard map-wide + progress paused for 3 s.
- **Interference**: another survivor or a tagger can body-push the stirrer away, or (v3: taggers only) **kick** the cauldron (hold E 1 s) → forced stop + the stirrer loses 15% progress. A kicked cauldron can't be used for 5 s.
- A tagger hitting the stirrer stops them (progress kept). The stirrer stands still while holding E (`cauldronRange`, 1.8 m); a kicker may move.

### Statues (after escaping)

- At 100% the survivor **escapes (confirmed win)** and turns into a statue that looks like map decoration.
- **Choosing the look**: on escape, 3 random entries from the map's statue list (stone statue, armor, bust ...) are offered; pick one within 5 s (first one on timeout), staying at the cauldron meanwhile.
- **Full disguise**: no name tag, no player color. Standing still, it can't be told from the map's ordinary statues. (The top portrait shows "escaped", never the position.)
- Invulnerable. No one can attack or interact with it, and it can't interact (gather, cauldron, heal, barriers).
- It can move to **block** taggers or survivors, but at 3.0 m/s and light enough to be pushed. Stays until the match ends.

## Map objects

| Object | Survivor | Tagger |
|---|---|---|
| **Window** | Vault: 0.9 s while running (loud), 1.6 s walking | 1.7 s |
| **Cabinet** (v2, removed in v3) | Enter 1 s → hidden. Exit 1 s | Open 2 s. A survivor inside → **instant role swap** (any state). Hiding is a big gamble |
| **Magic barrier** | Raise in 0.3 s → translucent wall across the passage; a tagger standing there is stunned 2 s. Survivors then pass through in 1.2 s | Can't pass. Breaks it in 2.5 s; a broken barrier is gone (single use) |

- Window: hold E within `vaultReach` of either face to vault; once started it finishes on its own. One user per window; the body leaves physics during the vault, so it can't be pushed off it (a hit or a down lands it at once). A running survivor's vault is loud (`Vault` event value 1).
- (v2, removed in v3) Cabinet: the door side is a field of the object; hold E in front of the door. Entering, leaving and opening each take the cabinet for that time (one user). A hidden survivor can't be seen, hit, healed or grabbed.
- Barrier: raising it pushes anyone standing in it out to their side; taggers there are stunned (no moving, attacking or interacting). Several survivors may pass at once.

(v2 context; cabinets are gone, but the same holds for footprints shown only to taggers.) **Known limit**: lockstep gives every peer the full state, so being hidden in a cabinet is only a rendering rule. A modified client could see who is inside, and with instant swaps that matters more than before. Accepted; noted in `docs/ENGINE_NOTES.md`.

## Perks

**Exhaustion**: mobility perks and some wildcard perks (Dead Hard) cause exhaustion (40 s); while exhausted, exhaustion perks can't be used. Exhaustion doesn't recover while running.

Tagger perks belong to the player and work whenever they are a tagger. Boil Over acts when any tagger has it. Sealing Sill acts when the tagger who has it vaults a window himself. Exhaustion runs as a timer that only counts down while not running. Dead Hard withstands a hit, but the tagger's swing still counts as a hit for their recovery.

### Tagger perks (while a tagger)

| Perk | Effect |
|---|---|
| Quick Hands | v3: shortens the tagger's cauldron kick time (v2: opening cabinets 50% faster) |
| Sealing Sill | After the tagger who has it vaults a window, that window is sealed for survivors for 15 s (taggers still cross it). 60 s cooldown per window |
| Boil Over | A failed cauldron timing check shows that cauldron to taggers for 5 s, and the pause becomes 6 s instead of 3 s |
| Hunter's Eye | Footprints last 50% longer |

### Mobility perks (while a survivor, cause exhaustion)

| Perk | Effect |
|---|---|
| Dash | Starting to run gives 1.5× speed for 3 s → exhausted |
| Breakfall | Landing from 2 m or higher gives 1.5× speed for 3 s → exhausted, and cuts the fall stiffness by 75% |
| Leap | Vaulting a window while running (the vault itself takes as long as ever) gives 1.5× speed for 3 s after landing → exhausted |
| Shadow Step | After crouching for 2 s, move at run speed while crouched for 4 s with no footprints → exhausted |

### Wildcard perks (while a survivor)

| Perk | Effect |
|---|---|
| Lightweight | Footprints fade 50% faster |
| Dead Hard | While Vulnerable and running, press Space → withstand attacks for 0.5 s (a hit doesn't change your state) → exhausted |
| Herb Sense | v2 name. v3 `Brew Sense`: see the progress of every cauldron through walls (`assets/tables/perks.table`) |
| Steady Hands | Cauldron timing success zone 50% wider; fail pause halved |

## Character sets (first version: 4; `assets/tables/sets.table` now has 8)

> **Checked 2026-12-19:** `sets.table` also has `wind` (Gust, 22 s), `mirror` (Decoy, 30 s), `bell` (Toll, 28 s) and `book` (Seal Note, 25 s). Survivor forms need no herbs in v3.

### Herbs and sources (v2, not in the game; map: Magic Academy at Night)

| Herb | Source |
|---|---|
| Moonpetal | Observatory roof |
| Embermoss | Alchemy lab |
| Frostroot | Underground storeroom |
| Starcap | Greenhouse |
| Mandrake | Garden fountain |
| Wispbloom | Library restricted section |

Each herb is needed by exactly two sets.

| Set | Tagger form / ability (cooldown) | Survivor form / herbs (v2) |
|---|---|---|
| Flame | Fire Witch / **Firewall**: a wall of fire ahead that blocks for 5 s (30 s) | Apprentice Alchemist / Embermoss, Moonpetal, Mandrake |
| Frost | Ice Knight / **Frost Field**: 4 m area slows survivors 30% for 8 s (25 s) | Apprentice Knight / Frostroot, Moonpetal, Wispbloom |
| Shadow | Shadow Stalker / **Blink**: teleport 12 m where you look, can't pass walls (20 s) | Apprentice Seer / Wispbloom, Starcap, Embermoss |
| Vine | Elder Druid / **Vine Snare**: slow projectile, roots the survivor hit for 1 s (25 s) | Apprentice Gardener / Mandrake, Frostroot, Starcap |

Ability key: right click.

## Controls (input actions in `assets/input.bindings`)

| Action | Default key |
|---|---|
| `move` / `look` | WASD / mouse |
| `run` (hold) / `runToggle` | Shift / unbound. Survivors walk (quiet, no footprints) unless running; taggers always move at their own speed |
| `crouch` | Ctrl |
| `primary` | Left click. Survivor: hold to stir a cauldron or open a powered exit gate (v2 also: gather, heal). Tagger: attack (hold = lunge) |
| `secondary` | Right click. Tagger: set ability |
| `fast` | Space. Survivor: window, barrier, timing check, the hatch. Tagger: window, barrier break; hold for grab and cauldron kick (v2 also: cabinet) |
| `activePerk` | E. Activated perks (Dead Hard) |
| `ping` | Middle click |

The input carries these buttons as they are (`GameInput.buttons`, `sim/World.h`); `sim/` decides what each means for a survivor or a tagger, so a role swap on a tick can't cross the inputs. Bots press the same bits (`interactButtons` in `sim/Bots.cpp`) and always run.

## Screens and UI (Dead by Daylight layout: `docs/DBD_OVERHAUL.md` 7; this section still describes the older Deadlock layout where it differs)

HUD today: top left the goal, remaining survivors, my herbs and cauldron progress; top right the time; bottom left everyone's state; bottom right my three perks (gray while they don't work in my role) and the tagger's ability or my exhaustion; right middle the event feed; bottom center the interaction prompts (key + action, from `sim/Interact.h`) and hold progress; center the timing check and a crosshair dot; the role banner shows in the top third for 2.5 s at match start and after a swap.

Shared engine flow (title → menu → lobby → loading → match → results → lobby). Style: `docs/ART_DIRECTION.md` (night-ink base, square thin-glass panels, saturation only for meaning: tagger = purple (`tagger` #8A4DE0 in `assets/ui/theme.ui`; first drafted as crimson), survivor = teal, escaped = gold; colors only as `$tokens` from `assets/ui/theme.ui`).

- **Lobby / loadout**: 8 set cards + 3 perk slots (no player colors).  The last choice is the default.
- **Top portrait bar**: 8 portraits, the 2 taggers left and survivors right, with state icons (healthy / vulnerable / downed / escaped = statue icon with gold frame). Time left in the middle.
- **Bottom center ability bar**:
  - Tagger: basic attack, ability (radial cooldown + key), tagger perk icon.
  - Survivor: (v2: 3 herb slots,) mobility perk (exhaustion gauge), wildcard perk, personal cauldron progress.
- **Crosshair ring**: progress of gathering, stirring, healing, swapping, breaking barriers. The cauldron timing check also runs on this ring (needle + success zone).
- **World markers**: sources of my herbs (stock count), cauldrons (in use / kicked), dropped herbs (only for those who need them), pings.
- **Statue choice**: on escape, 3 statue cards + 5 s timer in the middle of the screen.
- **Banners**: "Roles swapped!", "<name> escaped", "Endgame: 3 minutes".
- **Results**: escape order and times, stats.

## Save data (`SaveData`)

| Item | Contents |
|---|---|
| Matches / escapes | Matches played, matches escaped (won) |
| Fastest escape | Overall best + best per set |
| Tagger stats | Total hits, downs, swaps (grabs + cabinet catches) |

> **Checked 2026-12-19:** `source/app/SaveData.h` only saves `matchesStarted`, `lobbyChoice`, `perkTagger`, `perkMobility`, `perkWildcard` and `playerName`. The escape counts, fastest escape and tagger stats above are not implemented (ROADMAP M6).
| Last loadout | Set and 3 perks; the default on the next loadout screen |

## Bots

Built on the nav grid like the coop sample's chasers:

- Tagger: chase the nearest visible survivor, follow footprints, grab the downed, head for cauldrons being stirred (v2 also: check cabinets).
- Survivor: go to a free cauldron (v2: via the needed herb sources) or an open exit gate, flee when inside a terror radius, use windows and barriers. v3 bots do not heal.
- Statue: move in front of nearby taggers to block them.

## Tuning keys (draft)

| Key | Value | Meaning |
|---|---|---|
| `matchTime` | 600 | Match length (s) |
| `endgameSurvivors` / `endgameTime` | 2 / 180 | Endgame shortening condition and time left |
| `taggerCount` | 2 | Taggers |
| `vulnerableToHealthy` | 40 | Vulnerable → Healthy (s) |
| `downedToVulnerable` | 20 | Downed → Vulnerable (s) |
| `healMultiplier` | 3 | (v2, not in `Tuning.h`) Recovery rate while healed |
| `swapHoldTime` / `swapRange` | 1.0 / 1.5 | Swap hold time, distance |
| `tagHold` / `escapeBoost` / `tagBackImmunity` | 3 / 3 / 10 | Protection right after a swap |
| `attackRange` / `lungeTime` | 2.5 / 0.6 | Basic attack |
| `attackArc` / `attackHeight` / `lungeSpeed` / `cooldownSpeed` | 0.5 / 1.5 / 1.5 / 0.4 | Attack cone (cos), height reach (m), lunge speed ×, speed × during recovery |
| `healRange` / `startHold` | 1.5 / 3 | `healRange` is v2 and gone; `startHold`: starting taggers held (s) |
| `hitCooldown` / `missCooldown` | 2.5 / 1.5 | Attack recovery |
| `hitBoostMul` / `hitBoostTime` | 1.5 / 2 | Speed boost for a hit survivor |
| `survivorRun` / `walk` / `crouch` / `crawl` | 4.0 / 2.26 / 1.13 / 0.7 | Movement speeds |
| `taggerSpeed` / `statueSpeed` | 4.6 / 3.0 | Movement speeds |
| `terrorRadius` / `footprintLife` | 24 / 7 | Information |
| `gatherTime` / `sourceStock` / `stockRespawn` | 4 / 3 / 45 | (v2, not in `Tuning.h`) Herb gathering |
| `droppedHerbLife` | 60 | (v2, not in `Tuning.h`) Dropped herb returns to its source |
| `stirTime` / `skillCheckEvery` / `skillFailPause` | 14 / 5–9 / 3 | Cauldron |
| `kickPenalty` / `kickLockout` | 0.15 / 5 | Kicking |
| `gatherRange` / `pickupRange` / `cauldronRange` | 1.6 / 1.0 / 1.8 | Reach (m) |
| `skillWarn` / `skillNeedle` / `skillZone` / `skillGreat` | 0.6 / 1.6 / 0.26 / 0.06 | Timing check warning, needle sweep, success zone and great part (s); `skillZoneFrom`/`To` 40/85 (%), `skillGreatBonus` 2 (% of stirTime) |
| `statueMass` | 30 | Statue weight (kg; characters are 80) |
| `statueChoiceTime` | 5 | Statue look choice |
| `cabinetEnter` / `cabinetOpen` | 1 / 2 | (v2, not in `Tuning.h`) Cabinet |
| `exhaustTime` | 40 | Exhaustion |

## Code changes from the fuse version

> **Checked 2026-12-19:** this table is the 2026-12-07 migration. `source/sim/` has no `Fuse.cpp`, `Hide.cpp`, `Items.cpp` or `Props.cpp`; v3 added `Cauldrons.cpp`, `Exits.cpp`, `Crows.cpp`, and removed cabinet and herb code.

| Now | v2 |
|---|---|
| `sim/Fuse.cpp` | Removed. Replaced by states (healthy/vulnerable/downed) and recovery timers |
| `sim/Tag.cpp` | Grabbing the downed (hold E 1 s) + cabinet catch; `tagHold`/`escapeBoost`/`tagBackImmunity` reused. Basic attack in a new `sim/Attack.cpp` |
| `sim/Hide.cpp` | Replaced by cabinets (catch = instant swap) |
| `sim/Items.cpp`, `sim/Props.cpp` | Removed. Herb sources, cauldrons, windows, magic barriers added |
| `sim/Match.cpp` | Personal escape wins, 10 min + endgame shortening, `MatchFlow` with 1 round |
| `sim/Bots.cpp` | Bots rewritten per role |
| `tests/*.scenario` | Fuse/elimination scenarios replaced with swap, escape and cauldron scenarios |

## Out of scope (later candidates)

- More maps (Witch's Forest, Ruined Castle)
- Joining mid-match as a spectator for the next match (engine late join already exists)
