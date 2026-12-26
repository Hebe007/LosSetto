"""The NumPy pipeline (surfacegen.bulk) must build the same track as the pure-Python one, use far less memory,
and cache what it read."""
import time
from pathlib import Path

import numpy as np
import pytest

from surfacegen import bulk, cli
from surfacegen.kn5 import read_kn5
from surfacegen.surfaces import load_table
from surfacegen.ybn_xml import Tri

FIX = Path(__file__).parent / "fixtures"
COMMON = ["--keep-interiors", "--xml-dir", str(FIX), "--materials-dat", str(FIX / "materials.dat"),
          "--layout", "downtown", "--start", "105,202,6,0", "--weld", "0"]


def tri_sets(kn5_path):
    meshes, _ = read_kn5(kn5_path)
    out = {}
    for name, m in meshes.items():
        key = name[1:].rsplit("_", 1)[0]
        for t in range(0, len(m.indices), 3):
            out.setdefault(key, set()).add(tuple(tuple(round(c, 3) for c in m.vertices[i]) for i in m.indices[t:t + 3]))
    return out


def test_bulk_builds_the_same_track_as_python(tmp_path):
    cli.main(COMMON + ["--out", str(tmp_path / "py" / "gta_ls"), "--engine", "python"])
    cli.main(COMMON + ["--out", str(tmp_path / "np" / "gta_ls"), "--engine", "bulk", "--no-cache"])
    a = tri_sets(tmp_path / "py" / "gta_ls" / "gta_ls_downtown.kn5")
    b = tri_sets(tmp_path / "np" / "gta_ls" / "gta_ls_downtown.kn5")
    assert a.keys() == b.keys()
    for k in a:
        assert a[k] == b[k], k


def test_bulk_normals_match_triangles(tmp_path):
    cli.main(COMMON + ["--out", str(tmp_path / "gta_ls"), "--engine", "bulk", "--no-cache"])
    meshes, _ = read_kn5(tmp_path / "gta_ls" / "gta_ls_downtown.kn5")
    for m in meshes.values():
        for t in range(0, len(m.indices), 3):
            a, b, c = (np.array(m.vertices[i]) for i in m.indices[t:t + 3])
            n = np.cross(b - a, c - a)
            n /= np.linalg.norm(n)
            assert np.allclose(m.normals[m.indices[t]], n, atol=0.02)


def soup_of(tris):
    return bulk.soup_from_tris(tris)


def test_bulk_weld_closes_seams_and_drops_slivers():
    a = Tri((0, 0, 0), (1, 0, 0), (0, 1, 0), "T")
    b = Tri((1.01, 0.0, 0.0), (1, 1, 0), (0.0, 1.02, 0.0), "T")
    straddle = Tri((0.099, 5, 0), (1, 5, 0), (0, 6, 0), "T")
    straddle2 = Tri((0.101, 5, 0), (5, 5, 0), (5, 6, 0), "T")
    sliver = Tri((10, 0, 0), (10.01, 0, 0), (10, 1, 0), "T")
    s, merged, dropped = bulk.weld(soup_of([a, b, straddle, straddle2, sliver]), 0.05)
    assert dropped == 1
    assert merged == 4  # two seam corners, the straddling pair, the sliver's corner
    v = s.verts[s.tris]
    assert len({tuple(p) for p in v[0]} & {tuple(p) for p in v[1]}) == 2
    assert tuple(v[2][0]) == tuple(v[3][0])


def test_cache_round_trip_and_reuse(tmp_path, caplog):
    caplog.set_level("INFO")
    cache = tmp_path / "cache.npz"
    args = COMMON + ["--engine", "bulk", "--cache", str(cache)]
    cli.main(args + ["--out", str(tmp_path / "a" / "gta_ls")])
    assert cache.exists()
    caplog.clear()
    cli.main(args + ["--out", str(tmp_path / "b" / "gta_ls")])
    assert "using cache" in caplog.text and "reading" not in caplog.text
    assert tri_sets(tmp_path / "a" / "gta_ls" / "gta_ls_downtown.kn5") == tri_sets(tmp_path / "b" / "gta_ls" / "gta_ls_downtown.kn5")


def test_snow_and_ice_get_their_own_slippery_surfaces():
    table = load_table()
    keys = bulk.material_keys(["SNOW_COMPACT", "SNOW_DEEP", "ICE", "ICE_TARMAC", "TARMAC"], table)
    assert keys == ["SNOW", "SNOW", "ICE", "ICE", "ROAD"]
    from surfacegen.track import SURFACES
    assert SURFACES["ICE"]["FRICTION"] < SURFACES["SNOW"]["FRICTION"] < SURFACES["ROAD"]["FRICTION"]


def test_dirt_and_rock_drive_as_gravel_and_grass_stays_grass():
    # GTA's dirt paths are often SOIL, its desert rock SANDSTONE (round 16: dirt paths read as grass)
    table = load_table()
    keys = bulk.material_keys(["SOIL", "SANDSTONE_SOLID", "SANDSTONE_BRITTLE", "DIRT_TRACK", "SAND_LOOSE",
                               "GRASS_SHORT", "WOODCHIPS"], table)
    assert keys == ["GRAVEL", "GRAVEL", "GRAVEL", "GRAVEL", "SAND", "GRASS", "GRASS"]


def test_dusty_concrete_is_a_dirt_road_among_off_road_ground_and_paving_in_town():
    # round 18: a dirt road at -232, 4122 is CONCRETE_DUSTY in a file of sand, grass and rock
    def flat(x, mat):
        return Tri((x, 0, 0), (x + 1, 0, 0), (x, 1, 0), mat)
    b = bulk._Builder()
    b.add("hei_cs3_04_6.ybn", [flat(i, "SAND_LOOSE") for i in range(6)] + [flat(10 + i, "CONCRETE_DUSTY") for i in range(4)])
    b.add("ss1_town.ybn", [flat(20 + i, "TARMAC") for i in range(6)] + [flat(30 + i, "CONCRETE_DUSTY") for i in range(4)])
    s = b.soup()
    keys = bulk.classify(s, load_table(), 0.35)
    names = [bulk.KEYS[k] for k in keys]
    assert names[6:10] == ["GRAVEL"] * 4   # the dirt road among the sand
    assert names[16:20] == ["ROAD"] * 4    # a dusty lot in town stays road
    assert names[:6] == ["SAND"] * 6 and names[10:16] == ["ROAD"] * 6


def test_rally_grass_is_looser_with_a_little_more_drag():
    from surfacegen.track import RALLY
    assert RALLY["GRASS"]["FRICTION"] == 0.66
    assert RALLY["GRASS"]["DAMPING"] == 0.04


def test_bulk_is_fast_on_a_million_triangles(tmp_path):
    n = 500  # 500 x 500 grid of quads = 500k quads = 1M triangles
    xs, ys = np.meshgrid(np.arange(n + 1, dtype=np.float32), np.arange(n + 1, dtype=np.float32))
    verts = np.stack([xs.ravel(), ys.ravel(), np.zeros(xs.size, np.float32)], 1)
    i = np.arange(n * (n + 1)).reshape(n, n + 1)[:, :n].ravel()
    tris = np.concatenate([np.stack([i, i + 1, i + n + 1], 1), np.stack([i + 1, i + n + 2, i + n + 1], 1)]).astype(np.uint32)
    s = bulk.Soup(verts, tris, np.zeros(len(tris), np.uint16), np.zeros(len(tris), np.uint32), ["TARMAC"], ["grid"])
    t0 = time.perf_counter()
    s, _, _ = bulk.weld(s, 0.05)
    keys = bulk.classify(s, load_table(), 0.35)
    meshes = bulk.build_meshes(s, keys)
    bulk.write_kn5(tmp_path / "big.kn5", meshes, {})
    assert time.perf_counter() - t0 < 60
    m, _ = read_kn5(tmp_path / "big.kn5")
    assert sum(len(x.indices) for x in m.values()) == 3 * len(tris)


def test_dedupe_drops_copies_of_the_same_triangle_in_any_order():
    t = Tri((0, 0, 0), (1, 0, 0), (0, 1, 0), "T")
    copy = Tri((1, 0, 0), (0, 1, 0), (0, 0, 0), "T")      # same corners, rotated
    flipped = Tri((0, 0, 0), (0, 1, 0), (1, 0, 0), "T")   # same corners, other winding: still the same surface
    other = Tri((5, 0, 0), (6, 0, 0), (5, 1, 0), "T")
    s, removed = bulk.dedupe(soup_of([t, copy, flipped, other]))
    assert removed == 2 and len(s.tris) == 2


def test_dedupe_keeps_the_upward_copy_of_a_double_sided_surface():
    # GTA stores some thin surfaces (bridge decks) twice, facing up and facing down. Keeping whichever came first
    # made decks walls (a face pointing down is an underside: build_meshes turns it into WALL) - round 21's bridges.
    up = Tri((0, 0, 109), (1, 0, 109), (0, 1, 109), "CONCRETE")
    down = Tri((0, 0, 109), (0, 1, 109), (1, 0, 109), "CONCRETE")
    for order in ([down, up], [up, down]):
        s, removed = bulk.dedupe(soup_of(order))
        assert removed == 1
        meshes = bulk.build_meshes(s, bulk.classify(s, {"CONCRETE": "ROAD"}, 0.4))
        assert "ROAD" in meshes and "WALL" not in meshes


def _quads(x0, x1, y0, y1, z, step=1.0, up=True):
    """A flat piece of quads facing up (or wound facing down, as GTA has some road pieces)."""
    out = []
    xs = np.arange(x0, x1 + 1e-6, step)
    ys = np.arange(y0, y1 + 1e-6, step)
    for i in range(len(xs) - 1):
        for j in range(len(ys) - 1):
            a, b, c, d = (xs[i], ys[j], z), (xs[i + 1], ys[j], z), (xs[i + 1], ys[j + 1], z), (xs[i], ys[j + 1], z)
            out += [Tri(a, b, c, "CONCRETE"), Tri(a, c, d, "CONCRETE")] if up else \
                   [Tri(a, c, b, "CONCRETE"), Tri(a, d, c, "CONCRETE")]
    return out


def _facing_up(s):
    v = s.verts[s.tris].astype(np.float64)
    return np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0])[:, 2] > 0


def test_road_pieces_wound_upside_down_are_turned_up_but_real_undersides_stay():
    # round 21, -797, 2117: joints across a bridge stored facing down became walls on top of the deck (the tyres
    # dropped 16 cm through them onto a layer below). A joint 3 quads wide: its middle row touches only the joint.
    deck = _quads(0, 4, 0, 4, 10) + _quads(0, 4, 7, 11, 10)
    joint = _quads(0, 4, 4, 7, 10, up=False)
    # a slab elsewhere the right way round: its underside faces down and stays an underside
    slab_top = _quads(20, 24, 0, 4, 1.0)
    slab_bottom = _quads(20, 24, 0, 4, 0.8, up=False)
    s = soup_of(deck + joint + slab_top + slab_bottom)
    s, flipped = bulk.flip_inverted_roads(s)
    up = _facing_up(s)
    n_deck, n_joint, n_top = len(deck), len(joint), len(slab_top)
    assert flipped == n_joint
    assert up[:n_deck + n_joint].all()
    assert not up[n_deck + n_joint + n_top:].any()  # the slab's underside
    meshes = bulk.build_meshes(s, bulk.classify(s, {"CONCRETE": "ROAD"}, 0.4))
    assert len(meshes["ROAD"]) == n_deck + n_joint + n_top


def test_real_undersides_stay_undersides_a_tunnel_ceiling_and_a_tapered_slab(tmp_path):
    # review 2 Dec: a tunnel ceiling meeting the ground at the portal, or a slab tapering to an edge, shares
    # corners with a face-up surface too - but has the roof just above it, or folds back under the top
    ground = _quads(0, 4, 0, 4, 5.0)                    # the ground above the portal, level with the ceiling
    ceiling = _quads(0, 4, 4, 10, 5.0, up=False)        # the tunnel's ceiling, going in from the portal
    roof = _quads(0, 4, 4, 10, 6.0)                     # the hillside on top of it, 1 m up
    a, b, c, d = (20, 4, 10.0), (24, 4, 10.0), (24, 0, 9.8), (20, 0, 9.8)  # under the slab's top, sharing its edge
    slab = _quads(20, 24, 0, 4, 10.0) + [Tri(a, b, c, "CONCRETE"), Tri(a, c, d, "CONCRETE")]  # wound facing down
    s = soup_of(ground + ceiling + roof + slab)
    v = s.verts[s.tris].astype(np.float64)
    before = np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0])[:, 2] > 0
    s2, flipped = bulk.flip_inverted_roads(s)
    assert flipped == 0
    assert (_facing_up(s2) == before).all()


def _covered(s, keys, x, y, z):
    """an up-facing road triangle over (x, y) at about height z"""
    from surfacegen.probe import surfaces_at
    v = s.verts[s.tris].astype(np.float64)
    for k, tri in enumerate(v):
        if keys[k] != bulk.KEYS.index("ROAD"):
            continue
        (x1, y1, z1), (x2, y2, z2), (x3, y3, z3) = tri
        d = (y2 - y3) * (x1 - x3) + (x3 - x2) * (y1 - y3)
        if abs(d) < 1e-12:
            continue
        l1 = ((y2 - y3) * (x - x3) + (x3 - x2) * (y - y3)) / d
        l2 = ((y3 - y1) * (x - x3) + (x1 - x3) * (y - y3)) / d
        if min(l1, l2, 1 - l1 - l2) >= -1e-9 and abs(l1 * z1 + l2 * z2 + (1 - l1 - l2) * z3 - z) < 0.12:
            return True
    return False


def test_cracks_between_road_pieces_are_bridged_up_to_60_cm_at_the_same_height():
    # round 21, -667, 2451: a gap across the deck went 11.6 m down to the ground (GTA's round wheels roll over it,
    # AC's tyre looks straight down from one point and drops in)
    for gap, dz, bridged in ((0.3, 0.0, True), (0.55, 0.0, True), (1.0, 0.0, False), (0.3, 0.3, False)):
        s = soup_of(_quads(0, 4, 0, 4, 10) + _quads(0, 4, 4 + gap, 8 + gap, 10 + dz))
        keys = bulk.classify(s, {"CONCRETE": "ROAD"}, 0.4)
        s2, keys2, added = bulk.bridge_cracks(s, keys, 0.6)
        assert (added > 0) == bridged, (gap, dz)
        assert _covered(s2, keys2, 2.0, 4 + gap / 2, 10 + dz / 2) == bridged, (gap, dz)
        assert _facing_up(s2).all()


def test_map_bounds_drop_far_away_and_seabed():
    keep = Tri((100, 100, 30), (101, 100, 30), (100, 101, 30), "T")
    yankton = Tri((3200, -4800, 100), (3201, -4800, 100), (3200, -4799, 100), "T")
    seabed = Tri((0, -3000, -200), (1, -3000, -200), (0, -2999, -200), "T")
    sky = Tri((0, 0, 2400), (1, 0, 2400), (0, 1, 2400), "T")
    s = soup_of([keep, yankton, seabed, sky])
    mask = bulk.in_bounds(s, bulk.GTA_MAP_BOUNDS, zmin=-20, zmax=1500)
    assert mask.tolist() == [True, False, False, False]


def test_water_is_left_out_of_the_track(tmp_path):
    from surfacegen.surfaces import build_meshes as py_build
    road = Tri((0, 0, 0), (1, 0, 0), (0, 1, 0), "TARMAC")
    water = Tri((5, 0, 0), (6, 0, 0), (5, 1, 0), "WATER")
    table = load_table()
    s = soup_of([road, water])
    keys = bulk.classify(s, table, 0.35)
    meshes = bulk.build_meshes(s, keys)
    assert set(meshes) == {"__verts__", "ROAD"}
    assert set(py_build([road, water], table, None)) == {"ROAD"}


def test_kerb_faces_get_a_ramp_in_front():
    kerb = Tri((0, 0, 0), (1, 0, 0), (0, 0, 0.15), "CONCRETE")    # 15 cm vertical face, facing -y
    wall = Tri((5, 0, 0), (6, 0, 0), (5, 0, 2.0), "CONCRETE")     # 2 m: a real wall, no ramp
    floor = Tri((0, 1, 0.15), (1, 1, 0.15), (0, 2, 0.15), "CONCRETE")
    s = soup_of([kerb, wall, floor])
    keys = bulk.classify(s, load_table(), 0.35)
    s2, keys2, added = bulk.ramp_kerbs(s, keys, 0.35, 2.5)
    assert added == 1 and len(s2.tris) == 4
    ramp = s2.verts[s2.tris[-1]]
    assert sorted(map(tuple, np.round(ramp.astype(float), 3).tolist())) == [(0, -0.375, 0), (0, 0, 0.15), (1, -0.375, 0)]
    assert bulk.KEYS[keys2[-1]] == "ROAD"
    s3, _, none = bulk.ramp_kerbs(s, keys, 0.35, 0)
    assert none == 0 and len(s3.tris) == 3


def test_bulk_downward_faces_become_barriers_steep_ones_keep_their_key():
    up = Tri((0, 0, 0), (1, 0, 0), (0, 1, 0), "TARMAC")
    down = Tri((5, 0, 1), (5, 1, 1), (6, 0, 1), "TARMAC")
    kerb = Tri((0, 5, 0), (1, 5, 0), (0, 5, 0.15), "TARMAC")  # vertical, low: stays drivable
    s = soup_of([up, down, kerb])
    keys = bulk.classify(s, load_table(), 0.35)
    m = bulk.build_meshes(s, keys)
    assert len(m["ROAD"]) == 2 and len(m["WALL"]) == 1


def test_ramps_only_for_road_and_kerb_surfaces():
    kerb = Tri((0, 0, 0), (1, 0, 0), (0, 0, 0.15), "CONCRETE")
    rock = Tri((5, 0, 0), (6, 0, 0), (5, 0, 0.15), "ROCK")  # small step in terrain: no ramp
    s = soup_of([kerb, rock])
    keys = bulk.classify(s, load_table(), 0.35)
    _, _, added = bulk.ramp_kerbs(s, keys, 0.35, 2.5)
    assert added == 1


def test_shared_corners_same_triangles_much_smaller_file(tmp_path):
    import numpy as np
    from surfacegen.kn5 import read_kn5
    from surfacegen.surfaces import load_table
    n = 150  # bumpy 150 x 150 m ground: every triangle faces a slightly different way
    xs, ys = np.meshgrid(np.arange(n + 1, dtype=np.float32), np.arange(n + 1, dtype=np.float32))
    zs = (0.3 * np.sin(xs * 0.9) * np.cos(ys * 1.1)).astype(np.float32)
    verts = np.stack([xs.ravel(), ys.ravel(), zs.ravel()], 1)
    i = np.arange(n * (n + 1)).reshape(n, n + 1)[:, :n].ravel()
    tris = np.concatenate([np.stack([i, i + 1, i + n + 1], 1), np.stack([i + 1, i + n + 2, i + n + 1], 1)]).astype(np.uint32)
    s = bulk.Soup(verts, tris, np.zeros(len(tris), np.uint16), np.zeros(len(tris), np.uint32), ["TARMAC"], ["grid"])
    keys = bulk.classify(s, load_table(), 0.35)
    meshes = bulk.build_meshes(s, keys)
    bulk.write_kn5(tmp_path / "a.kn5", meshes, {})
    bulk.write_kn5(tmp_path / "b.kn5", meshes, {}, shared_corners=True)
    a, b = (tmp_path / "a.kn5").stat().st_size, (tmp_path / "b.kn5").stat().st_size
    assert b < a / 3

    def corners(path):  # every triangle's corners, rotated to start at its smallest (winding kept), sorted
        m, _ = read_kn5(path)
        out = []
        for mesh in m.values():
            v = np.round(np.asarray(mesh.vertices, np.float64).reshape(-1, 3), 3)
            t = v[np.asarray(mesh.indices).reshape(-1, 3)]                  # (k, 3 corners, 3)
            keyc = t[:, :, 0] * 1e6 + t[:, :, 1] * 1e3 + t[:, :, 2]
            start = np.argmin(keyc, axis=1)
            idx = (start[:, None] + np.arange(3)[None, :]) % 3
            out.append(np.take_along_axis(t, idx[:, :, None], axis=1).reshape(-1, 9))
        allc = np.concatenate(out)
        return allc[np.lexsort(allc.T[::-1])]
    assert np.array_equal(corners(tmp_path / "a.kn5"), corners(tmp_path / "b.kn5"))


def test_shared_corners_leave_walls_with_their_own_normals(tmp_path):
    import numpy as np
    from surfacegen.kn5 import read_kn5
    # a rocky "wall": two steep faces meeting at an edge, facing different ways
    v = np.array([[0, 0, 0], [0, 0, 5], [4, 3, 0], [4, 3, 5], [8, 0, 0], [8, 0, 5]], np.float32)
    t = np.array([[0, 2, 1], [1, 2, 3], [2, 4, 3], [3, 4, 5]], np.uint32)
    meshes = {"__verts__": bulk._to_ac(v), "WALL": t}
    bulk.write_kn5(tmp_path / "w.kn5", meshes, {}, shared_corners=True)
    m, _ = read_kn5(tmp_path / "w.kn5")
    wall = [x for k, x in m.items() if k.startswith("1WALL")][0]
    n = np.asarray(wall.normals).reshape(-1, 3)
    # each face's own direction: two distinct normals, none of them the averaged in-between one
    assert len(np.unique(np.round(n, 3), axis=0)) == 2


def _kn5_faces(path):
    """(face normal, its three corner normals) for every triangle in the kn5."""
    from surfacegen.kn5 import read_kn5
    m, _ = read_kn5(path)
    out = []
    for mesh in m.values():
        v = np.asarray(mesh.vertices, np.float64).reshape(-1, 3)
        n = np.asarray(mesh.normals, np.float64).reshape(-1, 3)
        for i in np.asarray(mesh.indices).reshape(-1, 3):
            f = np.cross(v[i[1]] - v[i[0]], v[i[2]] - v[i[0]])
            out.append((f / np.linalg.norm(f), n[i]))
    return out, m


def test_shared_corners_keep_sharp_edges_sharp(tmp_path):
    # flat road, a 0.3 m step down at x 4, a 30 cm strip below it (a bridge joint): measured 63 degrees off before
    v = np.array([[0, 0, 0], [4, 0, 0], [0, 0, 1], [4, 0, 1], [4, -0.3, 0], [4, -0.3, 1], [4.3, -0.3, 0],
                  [4.3, -0.3, 1]], np.float32)
    t = np.array([[0, 2, 1], [1, 2, 3], [1, 3, 4], [4, 3, 5], [4, 5, 6], [6, 5, 7]], np.uint32)
    bulk.write_kn5(tmp_path / "s.kn5", {"__verts__": v, "ROAD": t}, {}, shared_corners=True)
    faces, _ = _kn5_faces(tmp_path / "s.kn5")
    for face, corners in faces:
        for c in corners:
            c = c / np.linalg.norm(c)
            if face[1] > 0.9:  # flat road: straight up
                assert np.degrees(np.arccos(min(1.0, c[1]))) < 1.0
            else:              # the step face: its own (horizontal) direction
                assert abs(c[1]) < 0.02


def test_shared_corners_still_average_gentle_bends(tmp_path):
    s10 = np.sin(np.radians(10)) / np.cos(np.radians(10))
    v = np.array([[0, 0, 0], [2, 0, 0], [0, 0, 1], [2, 0, 1], [4, 2 * s10, 0], [4, 2 * s10, 1]], np.float32)
    t = np.array([[0, 2, 1], [1, 2, 3], [1, 3, 4], [4, 3, 5]], np.uint32)  # flat, then 10 degrees up
    bulk.write_kn5(tmp_path / "g.kn5", {"__verts__": v, "ROAD": t}, {}, shared_corners=True)
    _, m = _kn5_faces(tmp_path / "g.kn5")
    mesh = list(m.values())[0]
    verts = np.asarray(mesh.vertices).reshape(-1, 3)
    assert len(verts) == 6  # every corner stored once
    n = np.asarray(mesh.normals).reshape(-1, 3)
    edge = n[np.isclose(verts[:, 0], 2)]
    tilt = np.degrees(np.arccos(np.clip(edge[:, 1] / np.linalg.norm(edge, axis=1), -1, 1)))
    assert np.all((tilt > 3) & (tilt < 7))  # in between the two faces


def _grid(n, key="GRASS", z=None):
    """An n x n grid of 1 m cells in GTA space (z up), all one surface key (or a per-triangle key list)."""
    xs, ys = np.meshgrid(np.arange(n + 1, dtype=np.float32), np.arange(n + 1, dtype=np.float32))
    zs = np.zeros_like(xs) if z is None else z
    verts = np.stack([xs.ravel(), ys.ravel(), zs.ravel()], 1).astype(np.float32)
    i = np.arange(n * (n + 1)).reshape(n, n + 1)[:, :n].ravel()
    tris = np.concatenate([np.stack([i, i + 1, i + n + 1], 1), np.stack([i + 1, i + n + 2, i + n + 1], 1)]).astype(np.uint32)
    s = bulk.Soup(verts, tris, np.zeros(len(tris), np.uint16), np.zeros(len(tris), np.uint32), ["X"], ["grid"])
    keys = np.full(len(tris), bulk.KEYS.index(key), np.uint8) if isinstance(key, str) else np.asarray(key, np.uint8)
    return s, keys


def test_smoothing_rounds_a_sharp_offroad_edge_within_the_cap():
    s, keys = _grid(10)
    spike = 5 * 11 + 5
    s.verts[spike, 2] = 0.20
    out, moved = bulk.smooth_offroad(s, keys, 0.05)
    dz = out.verts[:, 2] - s.verts[:, 2]
    assert 0.02 < -dz[spike] <= 0.05 + 1e-6
    assert np.all(np.abs(dz) <= 0.05 + 1e-6)
    assert np.array_equal(out.verts[:, :2], s.verts[:, :2])  # never sideways
    assert moved > 0


def test_smoothing_never_moves_roads_or_their_edges():
    rng = np.random.default_rng(1)
    z = rng.uniform(-0.1, 0.1, (5, 11)).astype(np.float32)
    s0, _ = _grid(10, z=np.zeros((11, 11), np.float32))
    n = 10
    zs = np.zeros((11, 11), np.float32)
    zs[6:, :] = z  # bumpy gravel in the upper rows
    s, _ = _grid(n, z=zs)
    cy = s.verts[s.tris].mean(1)[:, 1]
    keys = np.where(cy < 4, bulk.KEYS.index("ROAD"), bulk.KEYS.index("GRAVEL")).astype(np.uint8)
    out, moved = bulk.smooth_offroad(s, keys, 0.05)
    road = np.unique(s.tris[keys == bulk.KEYS.index("ROAD")])
    assert np.array_equal(out.verts[road], s.verts[road])
    assert moved > 0


def test_smoothing_keeps_steep_offroad_faces_within_the_cap():
    zs = np.zeros((11, 11), np.float32)
    zs[:, 6:] = 0.3  # a 30 cm rock step across the grass
    s, keys = _grid(10, z=zs)
    out, _ = bulk.smooth_offroad(s, keys, 0.05)
    assert np.all(np.abs(out.verts[:, 2] - s.verts[:, 2]) <= 0.05 + 1e-6)


def test_smoothing_off():
    s, keys = _grid(4)
    s.verts[12, 2] = 0.5
    out, moved = bulk.smooth_offroad(s, keys, 0)
    assert moved == 0 and np.array_equal(out.verts, s.verts)


def _jittered(n, slope_deg=0.0, seed=3):
    """An irregular n x n mesh (corners jittered up to 0.3 m, like GTA's terrain) on a plane rising slope_deg
    along x, all GRAVEL."""
    rng = np.random.default_rng(seed)
    xs, ys = np.meshgrid(np.arange(n + 1, dtype=np.float64), np.arange(n + 1, dtype=np.float64))
    xs = xs + rng.uniform(-0.3, 0.3, xs.shape)
    ys = ys + rng.uniform(-0.3, 0.3, ys.shape)
    zs = np.tan(np.radians(slope_deg)) * xs
    s, keys = _grid(n, "GRAVEL", z=zs.astype(np.float32))
    s.verts[:, 0] = xs.ravel()
    s.verts[:, 1] = ys.ravel()
    return s, keys


def test_smoothing_leaves_an_even_slope_alone():
    s, keys = _jittered(12, 15.0)  # a 15 degree hillside, perfectly even, irregular triangles
    out, _ = bulk.smooth_offroad(s, keys, 0.05)
    assert np.max(np.abs(out.verts[:, 2] - s.verts[:, 2])) < 0.001


def test_smoothing_rounds_a_bump_on_a_slope():
    s, keys = _jittered(12, 15.0)
    bump = 6 * 13 + 6
    s.verts[bump, 2] += 0.10
    out, _ = bulk.smooth_offroad(s, keys, 0.05)
    assert out.verts[bump, 2] < s.verts[bump, 2] - 0.02
    others = np.abs(out.verts[:, 2] - s.verts[:, 2])
    assert np.all(others <= 0.05 + 1e-6)


def test_smoothing_keeps_open_mesh_edges_where_they_are():
    # a tile's open edge (a seam the weld couldn't join, a T-junction with a road): stays exactly as GTA's
    rng = np.random.default_rng(5)
    zs = rng.uniform(-0.05, 0.05, (11, 11)).astype(np.float32)
    s, keys = _grid(10, "GRAVEL", z=zs)
    out, moved = bulk.smooth_offroad(s, keys, 0.05)
    v = s.verts
    edge = (v[:, 0] == 0) | (v[:, 0] == 10) | (v[:, 1] == 0) | (v[:, 1] == 10)
    assert np.array_equal(out.verts[edge], v[edge])
    assert moved > 0  # the inside still smoothed
