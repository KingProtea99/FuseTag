"""Shared layouts of the Moonmire structures: the Blender pack (make_swamp_pack.py) models them and the map script
(art/maps/make_moonmire.py) places the matching collision, windows, barriers, cabinets and herb sources from the same numbers.
Plain data, no bpy: both scripts import it.

Coordinates are the ENGINE's, local to the asset origin: x east, y up, z north (meters). The Blender side converts with
bl(x, z, y) = (x, z, y): glTF export maps Blender (x, y, z) to glTF (x, z, -y), and the engine's import flips glTF z
(right-handed -> left-handed), so engine z = Blender y. (Before 2026-12-14 this was (x, -z, y), which mirrored every model
front to back against its collision and openings.)

Collision boxes: (name, cx, cy, cz, sx, sy, sz, yaw_degrees). cy is the box CENTER height above the asset's ground origin.
"""

WALL_H = 3.2       # one storey (academy rooms: 3.2)
WALL_T = 0.5
SILL_H = 1.0       # vault window sill height (academy: 1 m box from the floor)

# ---------------------------------------------------------------- Hermit's Hollow (the killer-shack role: one strong loop + a cellar)

# Roofed rooms (overhaul step 3, 2026-12-14): 1.5 x the floor area, a 4.5 m ceiling and 2.5 m doors, so the follow camera (3.8 m back,
# 1.4 m up) has room inside and a body passes a door without catching the frame
ROOF_H = 4.5       # wall height under a roof
DOOR_W = 2.5       # door opening width
DOOR_H = 2.6       # clear height under a door's lintel
HOLLOW_S = 1.22    # Hermit's Hollow, scaled from its first 9 x 7 plan (1.22^2 = 1.5 x the area); opening widths don't scale


def _hs(x, z):
    return (round(x * HOLLOW_S, 3), round(z * HOLLOW_S, 3))


# Main house: an octagon 11 x 8.5, stone base; drying room to the east; root cellar sunk to the south-east, entered by a stair
HOLLOW_HOUSE = [_hs(*p) for p in ((-4.5, -2.0), (-3.0, -3.5), (3.0, -3.5), (4.5, -2.0), (4.5, 2.0), (3.0, 3.5), (-3.0, 3.5), (-4.5, 2.0))]
HOLLOW_DRY = [_hs(*p) for p in ((4.5, -2.0), (9.0, -2.0), (9.0, 2.0), (4.5, 2.0))]
HOLLOW_SHARED = HOLLOW_DRY[3]  # start of the drying room's west wall, which is the house's east wall
# Openings on a wall segment: (segment start, segment end) -> list of (center offset along the segment from its start, width, kind)
HOLLOW_OPENINGS = {
    (_hs(3.0, 3.5), _hs(-3.0, 3.5)): [(3.0 * HOLLOW_S, 1.8, "window")],     # north: THE strong window (house <-> north yard)
    (_hs(-3.0, -3.5), _hs(3.0, -3.5)): [(2.4 * HOLLOW_S, DOOR_W, "door")],  # south porch door
    (_hs(4.5, -2.0), _hs(4.5, 2.0)): [(2.0 * HOLLOW_S, DOOR_W, "door")],    # house <-> drying room
    (_hs(9.0, -2.0), _hs(9.0, 2.0)): [(2.6 * HOLLOW_S, DOOR_W, "door")],    # drying room east door (outside)
    (_hs(4.5, -2.0), _hs(9.0, -2.0)): [(2.6 * HOLLOW_S, DOOR_W, "door")],   # drying room south: down to the cellar stair
}
# L-shaped dry-stone wall (1.1 m) south-west: a short line-of-sight loop; its north end keeps 2 m from the house's west corner
_W = HOLLOW_HOUSE[0]
HOLLOW_STONE_WALL = [((_W[0] - 2.0, _W[1] - 0.4), (_W[0] - 2.0, -8.0 * HOLLOW_S)), ((_W[0] - 2.0, -8.0 * HOLLOW_S), (-1.0, -8.0 * HOLLOW_S))]
STONE_WALL_H = 1.1
# Barrier: the 2 m gap between the stone wall's north end and the house's west corner: seals the south-west yard pocket
HOLLOW_BARRIER = (_W[0] - 1.0, _W[1] - 0.3, 2.0, 0.6)  # center x, z, width (along x), depth
# Root cellar: sunk 2.2 m, stone vault under a sod mound; the stair runs south from the drying room's south door
_SD = HOLLOW_DRY[0][0] + 2.6 * HOLLOW_S  # x of the drying room's south door
_SZ = HOLLOW_DRY[0][1]                   # z of the drying room's south wall
CELLAR_STAIR = {"x0": _SD - 1.25, "x1": _SD + 1.25, "z0": _SZ - 4.6, "z1": _SZ}  # from the door (ground) down to the floor: 2.5 m wide,
# 4.6 m long (25 degrees: a steeper one leaves steps over the nav's 0.4 m step height)
CELLAR = {"x0": _SD - 3.0, "x1": _SD + 4.0, "z0": _SZ - 10.2, "z1": _SZ - 4.6, "depth": 2.2}   # inner floor rectangle
CELLAR_CAULDRON = (_SD + 0.5, _SZ - 8.6)  # the cauldron under the vault: one way out
HOUSE_FLOOR = 0.15          # plank floor above the stone footing


# ---------------------------------------------------------------- Glasswake (stranded greenhouse river-ship): boardable, 2 levels

SHIP = {"length": 24.0, "beam": 7.0, "depth": 2.7, "roll": 3.0, "sink": 0.5}
# The deck is walkable: gangplank ramp at the stern (west), greenhouse on deck with a window to the bow deck, a hatch-less hold
SHIP_DECK_Y = 2.2           # deck walking height above the ground origin (after the sink)
SHIP_GREENHOUSE = {"x0": -4.0, "x1": 5.0, "half_w": 2.4, "h": 3.0}
SHIP_WINDOW = (5.0, 0.0)    # greenhouse bow wall window (x, z): thin side along x
# the ship lies across the channel (map 08): a gangplank from each bank, through a notch cut in the hull's raised ends.
# x0/x1: bank end / deck end; z: across the ship; bank: the bank's height at the far end, above the ship's ground (the map pads it)
SHIP_RAMP = {"x0": -18.5, "x1": -10.5, "width": 2.2, "z": -1.0, "bank": 1.7}
SHIP_BOW_RAMP = {"x0": 16.0, "x1": 9.0, "width": 2.2, "z": 0.0, "bank": 1.7}
SHIP_STILL = (-6.6, 1.6)     # the still on the aft deck (x, z), the chimney behind it on the same side: a lane past them on the other


# ---------------------------------------------------------------- Salt store (stilt pantry over a drained hollow)

# (2026-12-14: the room 1.5 x its first 9 x 4.8, the deck grown with it to keep the verandas; the stair 2.5 m wide)
SALT = {"w": 14.4, "d": 9.2, "stilt_h": 2.6, "cols": 7, "rows": 4, "floor_t": 0.3}
SALT_HOUSE = (5.5, 2.95, ROOF_H)  # half width, half depth, wall height: a 1.7 m veranda west/east, 1.65 m porches north/south
SALT_DOOR = (3.6, DOOR_W)       # east wall: offset from its south end, width (opens onto the veranda by the stair top)
SALT_WINDOW = (2.95, 1.8)       # west wall: offset from its north end (= z 0), width
SALT_STAIR = {"x": 8.2, "z0": -3.2, "z1": 2.6, "top": 4.6, "w": 2.5}  # along the east edge, ground (south) -> floor (north), 2.5 m wide,
# then a landing level with the floor up to the deck's north end ("top"): the stair meets the deck along 2 m, not at one edge


# ---------------------------------------------------------------- old dock

DOCK = {"length": 18.0, "width": 3.2, "deck_y": 0.3, "house": (-5.0, 4.05, 7.4, 6.1)}  # boathouse on the bank: center x, z, w, d
DOCK_WINDOW_W = 1.8  # (2026-12-14: 1.5 x the first 6 x 5 house, south wall kept at z 1)
# the dock runs out along +x over the channel; the boathouse door faces south (its south wall), a window in its north wall

# ---------------------------------------------------------------- tiles (engine local; collision boxes as above)
BOAT_SPLIT_SHIFT = (2.0, 0.6)   # where the bow half lands (Blender x, y = engine x, z): a 2.2 m gap between the halves = a barrier
SHRINE_WINDOW = (1.7, -1.0)     # between the arch piers (x 0.4 and 3.0): window 2.0 wide in the south wall (along x)
SHRINE_BARRIER = (2.5, 3.0, 2.0)  # the north wall's open end (x 1.5) to a stub wall (x 3.5 .. 5): center x, z, width along x
# (2026-12-14: every shrine a window + barrier pair, like a jungle gym)

# Gym (a jungle gym in the swamp: plank fence walls): a window in the long wall, a barrier in the gap between the short wall and a stub
GYM_WALLS = [((-4.5, 0.0), (1.5, 0.0)), ((1.5, 0.0), (1.5, 4.0)), ((1.5, 6.0), (1.5, 7.5))]
GYM_WINDOW = (-1.5, 0.0, 1.8)   # center x, z, width (in the long wall, along x)
GYM_BARRIER = (1.5, 5.0, 2.0)   # center x, z, width (along z)
GYM_WALL_H = 2.4

# Glasswake (2026-12-14): a window out of each side of the greenhouse onto the side walkway, a barrier at the top of the stern gangplank
SHIP_SIDE_WINDOWS = [(-1.75, -1, 1.5), (2.75, 1, 1.5)]  # bay center x, side (-1 port / 1 starboard), width (one rib bay)
SHIP_BARRIER = (-10.0, 2.4)   # x on the deck at the stern gangplank's top (across it, at SHIP_RAMP z), width


def bl(x, z, y=0.0):
    """Engine local (x, z, y up) -> Blender (x, y, z)."""
    return (x, z, y)


# ---------------------------------------------------------------- small places (engine local, cauldron at the origin)
# South ruins: an L of ruined walls north and east of the cauldron (the map's south edge is close behind it), a tower stump in the
# north-west corner, a window in the north wall
RUIN_WALLS = [((-5.0, 3.0), (3.0, 3.0)), ((3.0, 3.0), (3.0, -1.5))]
RUIN_WINDOW = (-1.0, 3.0, 1.8)   # center x, z, width (along x)
RUIN_TOWER = (-5.0, 3.0, 1.3, 3.4)  # center x, z, radius, height
RUIN_WALL_H = 2.4
# North rise: a ring of standing stones round the cauldron, open to the south between two stones: a barrier
HENGE_STONES = [(-4.5, 0.0), (-3.2, 3.2), (0.0, 4.5), (3.2, 3.2), (4.5, 0.0), (3.4, -3.0), (-3.4, -3.0), (-1.9, -4.5), (1.9, -4.5)]
HENGE_STONE = (1.4, 0.9, 2.6)    # width (across the ring), depth, height
HENGE_BARRIER = (0.0, -4.5, 2.4)  # center x, z, width (along x): between the two south stones

