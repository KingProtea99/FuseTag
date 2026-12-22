# FuseTag assets: sources and licenses

Everything under `assets/` and `art/` is made for this game from code:

| Files | Made by |
|---|---|
| `assets/models/characters/capsule/*.glb` | `blender -b -P art/blender/make_capsule_character.py` builds the shared parts, head props and torso outfits. Match each prop and outfit to its row in `assets/tables/sets.table`. |
| `assets/ui/portraits/*_survivor.png` | Run `ROLES=survivor blender -b -P art/blender/render_capsule_portraits.py` after rebuilding the capsule parts. |
| `assets/models/characters/monster/*.glb`, `assets/ui/portraits/*_tagger.png` | `ROLES=tagger blender -b -P art/blender/make_monsters.py -P art/blender/render_capsule_portraits.py` |
| Moonmire lanterns | `blender -b --factory-startup -P art/swamp/make_swamp_pack.py -- prop_lantern_post landmark_hollow landmark_dock landmark_glasswake --no-render` rebuilds the standalone lamp and three landmarks with built-in lamps. |
| Academy oak, pine and bush in `assets/models/props/` | `blender -b --factory-startup -P art/blender/make_map_props.py -- --plants-only` rebuilds just the three vertex-colored plants. |
| `assets/models/**/*.glb` | `art/blender/make_models.py` in Blender 5.2 (`blender -b -P art/blender/make_models.py`); the `.blend` files next to it are its output, editable by hand |
| `assets/sounds/*.wav` | `art/sounds/make_sounds.py`; swamp ambience `amb_*.wav` by `art/sounds/make_swamp_ambience.py` (Python standard library, fixed seed); chase music `music_bass/drums/lead.wav` by `art/sounds/make_music_sf.py` (fluidsynth + FluidR3_GM SoundFont + python-mido, fixed seed) |
| `assets/ui/icons/perk_*.png` | `art/ui/make_perk_icons.py` (Python standard library; `--sheet` writes the review sheet `art/ui/perk_icons_sheet.png`) |
| `assets/lut/moonlight.cube` | `art/lut/make_moonlight_lut.py` (Python standard library) |
| `assets/effects/*.fx`, `assets/scenes/*.scene`, `assets/tables/*.table` | written by hand / the editor |

Exceptions (fonts, SIL Open Font License 1.1; ship each license file next to its font):

| File | Font | License file | Source (downloaded 2026-12-08) |
|---|---|---|---|
| `assets/fonts/Pretendard-Medium.otf`, `Pretendard-Bold.otf` | [Pretendard](https://github.com/orioncactus/pretendard) | `Pretendard-OFL.txt` | `orioncactus/pretendard` `packages/pretendard/dist/public/static/` |
| `assets/fonts/SongMyung-Regular.ttf` | Song Myung (The SongMyung Project Authors) | `SongMyung-OFL.txt` | `google/fonts` `ofl/songmyung/` |

## Third-party packs (CC0)

All by Kay Lousberg ([kaylousberg.com](https://www.kaylousberg.com), license CC0 1.0, no attribution required), downloaded 2026-12-08 from
`github.com/KayKit-Game-Assets/<repository>` (each repository's `LICENSE.txt` states CC0). Converted with `art/blender/import_pack.py`
(the packs already share one gradient-texture look, so no palette atlas is applied: `--atlas` left out); the original packs are not in the repository.

| Pack (version) | Repository | Files used | Where |
|---|---|---|---|
| Character Pack: Adventurers (1.0) | `KayKit-Character-Pack-Adventures-1.0` | `Characters/gltf/{Barbarian,Knight,Mage,Rogue_Hooded}.glb` | `assets/models/characters/` (survivor forms) |
| Character Pack: Skeletons (1.0) | `KayKit-Character-Pack-Skeletons-1.0` | `Characters/gltf/Skeleton_{Warrior,Mage,Rogue,Minion}.glb` | `assets/models/characters/` (tagger forms) |

Also downloaded but not used yet: Dungeon Remastered 1.0, Halloween Bits 1.0, Furniture Bits 1.0 (same author, same license; none has a cauldron or a wardrobe).
Conversion: 1.7 m tall, held weapons and shields removed (`--drop-meshes`), only the clips `assets/animation/kaykit.anim` uses kept (`--keep-actions`):

```
blender -b -P art/blender/import_pack.py -- --pack <pack>/Characters/gltf/<Name>.glb --out assets/models/characters --kind character --height <Name>=1.7 \
  --keep-actions Idle,Walking_A,Running_A,Running_B,Jump_Idle,Lie_Idle,Cheer,Unarmed_Melee_Attack_Punch_A,Interact,Hit_A \
  --drop-meshes 1H_,2H_,Shield,Mug,Spellbook,Wand,Staff,Crossbow,Knife,Throwable,Axe
```

## Import pipeline for packs (docs/DBD_OVERHAUL.md 2)

`art/blender/import_pack.py` brings CC0 packs (KayKit, Quaternius, Kenney) into one look: target heights, a triangle budget check, glTF export into
`assets/models/`, optionally one shared palette-atlas material (`art/atlas/palette.png`, made by
`blender -b -P art/blender/import_pack.py -- --make-atlas art/atlas/palette.png`) for packs whose UVs don't carry their own palette.
When a pack is imported, list it above: pack, author, version, license, source link, files used. CC-BY items (game-icons.net) also go in the game's credits screen.
