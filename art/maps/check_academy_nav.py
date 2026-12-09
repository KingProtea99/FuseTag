"""Checks that every place in assets/scenes/academy.scene can be walked to (python3 -I art/maps/check_academy_nav.py [--png out.png]).

A stand-in for the game's nav bake (sim NavGrid: 0.5 m cells, 1.8 m headroom, 0.4 m steps), done on the scene's collision boxes:
every solid (turned ones too: the floor height of a column is where a vertical line leaves the box), windows and barriers counted as
passable (bots vault and break them), then a flood fill from spawn 1. Prints every game object (herb source, cauldron, cabinet,
spawn, window) whose floor is not reached, and walkable patches bigger than a few cells that are cut off: those are broken stairs,
steps too high or doors too narrow. --crevices also lists long strips narrower than CREVICE (wall-walks are expected there).
Map v4 checks (docs/IMPROVEMENTS_2026-12-09c/01_MAP.md 3): dead-end strips (walkable corridors that lead nowhere and hold no game
object), empty ground (10 x 10 m squares of open floor with nothing to loop around) and the links between the four levels.
Exit code 1 if anything important is unreachable or a dead end is found. numpy only.
"""
import math
import os
import sys
from collections import deque

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
SCENE = os.path.join(HERE, "..", "..", "assets", "scenes", "academy.scene")
CELL, HEAD, STEP, RADIUS = 0.5, 1.8, 0.4, 0.45
CREVICE = 1.0  # m: open floor narrower than this between two walls is reported (a 0.9 m body wedges in it)
X0, X1, Z0, Z1 = -49.0, 49.0, -41.0, 41.0
NX, NZ = int((X1 - X0) / CELL), int((Z1 - Z0) / CELL)


def read_scene():
    ents, b = [], {}
    for line in open(SCENE, encoding="utf-8").read().splitlines():
        if line == "end":
            ents.append(b)
            b = {}
        elif " " in line:
            k, v = line.split(" ", 1)
            if k == "field":
                b.setdefault("fields", []).append(v)
            else:
                b.setdefault(k, v)
    return ents


def vec(s):
    return np.array([float(v) for v in s.split()])


def quat_matrix(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def columns(pos, scale, rot):
    """For every cell column crossing the box: (ix, iz, bottom y, top y)."""
    r = quat_matrix(rot)
    half = scale / 2
    corners = np.array([[sx, sy, sz] for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]) * half
    world = corners @ r.T + pos
    ix0, ix1 = int(math.floor((world[:, 0].min() - X0) / CELL)), int(math.ceil((world[:, 0].max() - X0) / CELL))
    iz0, iz1 = int(math.floor((world[:, 2].min() - Z0) / CELL)), int(math.ceil((world[:, 2].max() - Z0) / CELL))
    ix0, iz0, ix1, iz1 = max(ix0, 0), max(iz0, 0), min(ix1, NX), min(iz1, NZ)
    if ix1 <= ix0 or iz1 <= iz0:
        return None
    gx, gz = np.meshgrid(np.arange(ix0, ix1), np.arange(iz0, iz1), indexing="ij")
    cx, cz = X0 + (gx + 0.5) * CELL, Z0 + (gz + 0.5) * CELL
    # local = R^T (P - pos), P = (cx, y, cz): linear in y -> local = a + b*y
    inv = r.T
    a = np.stack([cx - pos[0], -pos[1] * np.ones_like(cx), cz - pos[2]], -1) @ inv.T
    bvec = inv[:, 1]
    lo = np.full(cx.shape, -1e9)
    hi = np.full(cx.shape, 1e9)
    ok = np.ones(cx.shape, bool)
    for k in range(3):
        if abs(bvec[k]) < 1e-9:
            ok &= np.abs(a[..., k]) <= half[k]
        else:
            t1, t2 = (-half[k] - a[..., k]) / bvec[k], (half[k] - a[..., k]) / bvec[k]
            lo = np.maximum(lo, np.minimum(t1, t2))
            hi = np.minimum(hi, np.maximum(t1, t2))
    ok &= hi > lo
    return gx[ok], gz[ok], lo[ok], hi[ok]


def main():
    ents = read_scene()
    cols = {}  # (ix, iz) -> list of (bottom, top)
    objects = []
    for e in ents:
        kind, name = e.get("kind"), e.get("name", "")
        if "position" not in e:
            continue
        pos, scale, rot = vec(e["position"]), vec(e["scale"]), vec(e["rotation"])
        if kind in ("HerbSource", "Cauldron", "Cabinet", "spawn", "VaultWindow", "Barrier", "StatueSpot"):
            objects.append((kind, name, pos, scale))
        if kind != "solid" or name.startswith("Boundary"):
            continue
        got = columns(pos, scale, rot)
        if got is None:
            continue
        for ix, iz, lo, hi in zip(*got):
            cols.setdefault((int(ix), int(iz)), []).append((float(lo), float(hi)))
    # walkable floors per column: a box top with HEAD of free space above it
    floors = {}
    for key, spans in cols.items():
        spans.sort()
        out = []
        for lo, hi in spans:
            top = hi
            if any(l2 < top + HEAD and h2 > top + 0.05 for l2, h2 in spans if (l2, h2) != (lo, hi)):
                continue
            if all(abs(top - f) > 0.05 for f in out):
                out.append(top)
        if out:
            floors[key] = out
    # agent radius: a floor needs its neighbours within RADIUS to be floors at about the same height (walls and edges keep away)
    reach = int(math.ceil(RADIUS / CELL - 0.01))
    eroded = {}
    for (ix, iz), fl in floors.items():
        keep = []
        for f in fl:
            good = True
            for dx in range(-reach, reach + 1):
                for dz in range(-reach, reach + 1):
                    if dx * dx + dz * dz > reach * reach or (dx == 0 and dz == 0):
                        continue
                    nb = floors.get((ix + dx, iz + dz))
                    if not nb or min(abs(g - f) for g in nb) > STEP * 1.5:
                        good = False
                        break
                if not good:
                    break
            if good:
                keep.append(f)
        if keep:
            eroded[(ix, iz)] = keep
    # crevices: floor cells pinched between two blockers closer than a body (CREVICE) on opposite sides: a pawn walks in and wedges
    def blocked_at(key, y):  # a solid rising above head-free floor at y (a drop off an edge is not a blocker here)
        for lo, hi in cols.get(key, ()):
            if lo < y + HEAD and hi > y + STEP:
                return True
        return False
    crevice = set()
    for (ix, iz), fl in floors.items():
        for f in fl:
            for dx, dz in ((1, 0), (0, 1)):
                left_hit = right_hit = None
                for d in range(1, 4):  # up to 1.5 m each way
                    if left_hit is None and blocked_at((ix - dx * d, iz - dz * d), f):
                        left_hit = d
                    if right_hit is None and blocked_at((ix + dx * d, iz + dz * d), f):
                        right_hit = d
                if left_hit and right_hit and (left_hit + right_hit - 1) * CELL < CREVICE:
                    crevice.add(((ix, iz), round(f, 2), (dx, dz)))
    # windows and barriers: their opening cells count as floor at the sill's base (bots vault / break through)
    for kind, name, pos, scale in objects:
        if kind not in ("VaultWindow", "Barrier"):
            continue
        base = pos[1] - scale[1] / 2
        for dx in np.arange(-scale[0] / 2 - 1.0, scale[0] / 2 + 1.0, CELL / 2):
            for dz in np.arange(-scale[2] / 2 - 1.0, scale[2] / 2 + 1.0, CELL / 2):
                key = (int((pos[0] + dx - X0) / CELL), int((pos[2] + dz - Z0) / CELL))
                fl = eroded.setdefault(key, [])
                if all(abs(f - base) > 0.05 for f in fl):
                    fl.append(base)
    # flood fill
    def near(key, y):
        fl = eroded.get(key)
        if not fl:
            return None
        best = min(fl, key=lambda f: abs(f - y))
        return best if abs(best - y) <= STEP else None

    spawn = next(o for o in objects if o[0] == "spawn")
    sk = (int((spawn[2][0] - X0) / CELL), int((spawn[2][2] - Z0) / CELL))
    sy = near(sk, spawn[2][1] - 0.9) if near(sk, spawn[2][1] - 0.9) is not None else min(eroded.get(sk, [0]), key=lambda f: abs(f - spawn[2][1] + 0.9))
    seen = {(sk, round(sy, 2))}
    q = deque([(sk, sy)])
    while q:
        (ix, iz), y = q.popleft()
        for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nk = (ix + dx, iz + dz)
            f = near(nk, y)
            if f is None:
                continue
            tag = (nk, round(f, 2))
            if tag not in seen:
                seen.add(tag)
                q.append((nk, f))
    reached = {}
    for k, f in seen:
        reached.setdefault(k, []).append(f)

    def reachable(pos, floor_y, radius=1.6):
        r = int(radius / CELL)
        k0 = (int((pos[0] - X0) / CELL), int((pos[2] - Z0) / CELL))
        for dx in range(-r, r + 1):
            for dz in range(-r, r + 1):
                for f in reached.get((k0[0] + dx, k0[1] + dz), []):
                    if abs(f - floor_y) <= 0.6:
                        return True
        return False

    bad = 0
    for kind, name, pos, scale in objects:
        floor_y = pos[1] - (0.9 if kind == "spawn" else scale[1] / 2 if kind in ("Cabinet", "VaultWindow", "Barrier") else
                            0.5 if kind == "Cauldron" else 0.0)
        radius = 2.4 if kind in ("Cabinet", "Cauldron") else 1.6
        if not reachable(pos, floor_y, radius):
            important = kind in ("HerbSource", "Cauldron", "Cabinet", "spawn")
            bad += important
            print("%s %-10s %-34s at (%.1f, %.1f, %.1f)" % ("UNREACHABLE" if important else "unreached  ", kind, name, pos[0], floor_y, pos[2]))
    # cut-off walkable patches (connected groups of floor cells not reached)
    left = {(k, round(f, 2)) for k, fl in eroded.items() for f in fl} - seen
    patches = []
    while left:
        start = left.pop()
        group = [start]
        dq = deque([start])
        while dq:
            (ix, iz), y = dq.popleft()
            for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nk = (ix + dx, iz + dz)
                for f in eroded.get(nk, []):
                    tag = (nk, round(f, 2))
                    if tag in left and abs(f - y) <= STEP:
                        left.discard(tag)
                        group.append(tag)
                        dq.append(tag)
        if len(group) >= 12:
            xs = [X0 + (g[0][0] + 0.5) * CELL for g in group]
            zs = [Z0 + (g[0][1] + 0.5) * CELL for g in group]
            ys = [g[1] for g in group]
            patches.append((len(group), min(xs), max(xs), min(zs), max(zs), min(ys), max(ys)))
    for n, ax, bx, az, bz, ay, by in sorted(patches, reverse=True)[:25]:
        print("cut off: %5d cells  x %.1f..%.1f  z %.1f..%.1f  y %.2f..%.2f" % (n, ax, bx, az, bz, ay, by))
    # crevice groups (only long ones: a doorway is short across its passage)
    rest = set(crevice)
    groups = []
    while rest:
        start = rest.pop()
        grp = [start]
        dq = deque([start])
        while dq:
            (ix, iz), y, ax = dq.popleft()
            for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                tag = ((ix + dx, iz + dz), y, ax)
                if tag in rest:
                    rest.discard(tag)
                    grp.append(tag)
                    dq.append(tag)
        if len(grp) >= 5:
            xs = [X0 + (g[0][0] + 0.5) * CELL for g in grp]
            zs = [Z0 + (g[0][1] + 0.5) * CELL for g in grp]
            groups.append((len(grp), min(xs), max(xs), min(zs), max(zs), grp[0][1]))
    for n, ax, bx, az, bz, y in sorted(groups, reverse=True) if "--crevices" in sys.argv else ():
        print("crevice: %3d cells  x %.1f..%.1f  z %.1f..%.1f  y %.2f" % (n, ax, bx, az, bz, y))
    # dead ends: on a 1 m grid of reached floor (per level), peel off nodes with one neighbour or none until none is left; a peeled
    # chain of DEAD_LEN m or more without a game object in it is a corridor that leads nowhere
    DEAD_LEN = 5
    coarse = {}
    for (ix, iz), fl in reached.items():
        for f in fl:
            coarse.setdefault((ix // 2, iz // 2, round(f)), 0)
            coarse[(ix // 2, iz // 2, round(f))] += 1
    nodes = {k for k, n in coarse.items() if n >= 2}
    def nbrs(k):
        x, z, y = k
        return [n for n in ((x + 1, z, y), (x - 1, z, y), (x, z + 1, y), (x, z - 1, y), (x + 1, z, y + 1), (x + 1, z, y - 1),
                            (x - 1, z, y + 1), (x - 1, z, y - 1), (x, z + 1, y + 1), (x, z + 1, y - 1), (x, z - 1, y + 1), (x, z - 1, y - 1))
                if n in alive]
    alive = set(nodes)
    peeled = {}
    frontier = [k for k in alive if len(nbrs(k)) <= 1]
    order = 0
    while frontier:
        nxt = []
        for k in frontier:
            if k in alive and len(nbrs(k)) <= 1:
                alive.discard(k)
                peeled[k] = order
                nxt += nbrs(k)
        frontier = nxt
        order += 1
    obj_cells = set()
    for kind, name, pos, scale in objects:
        if kind in ("HerbSource", "Cauldron", "Cabinet", "spawn"):
            cx, cz = int((pos[0] - X0) / CELL) // 2, int((pos[2] - Z0) / CELL) // 2
            for dx in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    obj_cells.add((cx + dx, cz + dz))
    left_p = set(peeled)
    dead = []
    while left_p:
        start = left_p.pop()
        grp = [start]
        dq = deque([start])
        while dq:
            k = dq.popleft()
            x, z, y = k
            for n in ((x + 1, z, y), (x - 1, z, y), (x, z + 1, y), (x, z - 1, y)):
                if n in left_p:
                    left_p.discard(n)
                    grp.append(n)
                    dq.append(n)
        if len(grp) >= DEAD_LEN and not any((g[0], g[1]) in obj_cells for g in grp):
            xs = [X0 + (g[0] * 2 + 1) * CELL for g in grp]
            zs = [Z0 + (g[1] * 2 + 1) * CELL for g in grp]
            dead.append((len(grp), min(xs), max(xs), min(zs), max(zs), grp[0][2]))
    for n, ax, bx, az, bz, y in sorted(dead, reverse=True):
        print("DEAD END: %3d m  x %.1f..%.1f  z %.1f..%.1f  y %d" % (n, ax, bx, az, bz, y))
    # empty ground: 10 x 10 m squares, per level, mostly reached floor with no solid rising above it and no window or barrier
    SQ = int(10 / CELL)
    loopers = set()
    for (ix, iz), spans in cols.items():
        for lo, hi in spans:
            loopers.add((ix // SQ, iz // SQ, round(lo)))
            loopers.add((ix // SQ, iz // SQ, round(hi)))
    for kind, name, pos, scale in objects:
        if kind in ("VaultWindow", "Barrier", "StatueSpot", "Cauldron", "Cabinet"):
            loopers.add((int((pos[0] - X0) / CELL) // SQ, int((pos[2] - Z0) / CELL) // SQ, "obj"))
    area = {}
    for (ix, iz), fl in reached.items():
        for f in fl:
            area.setdefault((ix // SQ, iz // SQ, round(f)), set()).add((ix, iz))
    empty = []
    for (sx, sz, y), cells in area.items():
        if len(cells) < SQ * SQ * 0.85 or (sx, sz, "obj") in loopers:
            continue
        rising = False
        for (ix, iz) in cells:
            for lo, hi in cols.get((ix, iz), ()):
                if lo < y + HEAD and hi > y + 1.0:
                    rising = True
                    break
            if rising:
                break
        if not rising:
            empty.append((X0 + sx * SQ * CELL, Z0 + sz * SQ * CELL, y))
    for x, z, y in sorted(empty):
        print("empty ground: x %.0f..%.0f  z %.0f..%.0f  y %d" % (x, x + 10, z, z + 10, y))
    # level links: places where walking crosses from one level band to the next (stairs and ramps), grouped
    bands = (-4, 0, 4, 8)
    def band(y):
        return min(range(len(bands)), key=lambda i: abs(bands[i] - y))
    links = {}
    for (ix, iz), fl in reached.items():
        for f in fl:
            if abs(f - bands[band(f)]) > 0.6:  # on a slope between levels
                links.setdefault(tuple(sorted({band(f - 1.9), band(f + 1.9)})), set()).add((ix // 8, iz // 8))
    for pair, cells in sorted(links.items()):
        if len(pair) == 2:
            groups_l, rest_l = 0, set(cells)
            while rest_l:
                groups_l += 1
                dq = deque([rest_l.pop()])
                while dq:
                    x, z = dq.popleft()
                    for n in ((x + 1, z), (x - 1, z), (x, z + 1), (x, z - 1)):
                        if n in rest_l:
                            rest_l.discard(n)
                            dq.append(n)
            print("level link %+d <-> %+d: %d places" % (bands[pair[0]], bands[pair[1]], groups_l))
    bad += len(dead)
    print("reached %d floor cells of %d; %d important objects unreachable; %d crevices; %d dead ends; %d empty squares" %
          (len(seen), sum(len(v) for v in eroded.values()), bad - len(dead), len(groups), len(dead), len(empty)))
    if "--png" in sys.argv:
        import struct, zlib
        img = np.zeros((NZ, NX, 3), np.uint8)
        for (ix, iz), fl in eroded.items():
            img[NZ - 1 - iz, ix] = (90, 40, 40)
        for (ix, iz), fl in reached.items():
            v = int(np.clip(80 + max(fl) * 10, 0, 255))
            img[NZ - 1 - iz, ix] = (40, v, 60)
        for kind, name, pos, scale in objects:
            ix, iz = int((pos[0] - X0) / CELL), int((pos[2] - Z0) / CELL)
            if 0 <= ix < NX and 0 <= iz < NZ:
                img[max(NZ - 2 - iz, 0):NZ - iz, ix:ix + 2] = (255, 255, 255)
        raw = b"".join(b"\x00" + img[y].tobytes() for y in range(NZ))
        chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
        with open(sys.argv[sys.argv.index("--png") + 1], "wb") as f:
            f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", NX, NZ, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
