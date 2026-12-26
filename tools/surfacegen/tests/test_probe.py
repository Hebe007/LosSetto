import math
from pathlib import Path

from surfacegen import bulk, probe
from surfacegen.ybn_xml import Tri


def test_probe_reports_files_and_filters(tmp_path, capsys):
    near_origin_underpass = [Tri((-50, -50, 8), (60, -50, 8), (-50, 60, 12), "TARMAC")]  # looks like an interior
    road = [Tri((200, 200, 30), (260, 200, 30), (200, 260, 30), "TARMAC")]
    b = bulk._Builder()
    b.add("underpass_0.ybn.xml", near_origin_underpass)
    b.add("road_0.ybn.xml", road)
    cache = tmp_path / "c.npz"
    bulk.save_cache(cache, b.soup(), "sig")
    probe.main(["--cache", str(cache), "--at", "0,0"])
    out = capsys.readouterr().out
    assert "underpass_0.ybn.xml" in out and "LEFT OUT as interior" in out
    assert "road_0.ybn.xml" not in out
    probe.main(["--cache", str(cache), "--at", "220,210"])
    out = capsys.readouterr().out
    assert "road_0.ybn.xml" in out and "z 30.0" in out and "TARMAC" in out


def test_generator_probe_shows_placed_interiors(tmp_path, capsys):
    from pathlib import Path
    from surfacegen import cli
    fix = Path(__file__).parent / "fixtures"
    xml = tmp_path / "xml"
    xml.mkdir()
    (xml / "test_tunnel1.ybn.xml").write_text((fix / "small.ybn.xml").read_text())
    ymap = tmp_path / "ymap"
    ymap.mkdir()
    (ymap / "t.ymap.xml").write_text((fix / "tunnel.ymap.xml").read_text())
    cli.main(["--no-cache", "--xml-dir", str(xml), "--ymap-dir", str(ymap), "--out", str(tmp_path / "gta_ls"),
              "--layout", "t", "--start", "-2600,2950,20,0", "--probe", "-2600,2955"])
    out = capsys.readouterr().out
    assert "test_tunnel1@1" in out


def test_probe_file_probes_every_spot(tmp_path, capsys):
    from pathlib import Path
    from surfacegen import cli
    fix = Path(__file__).parent / "fixtures"
    holes = tmp_path / "gta_link_holes.txt"
    holes.write_text("111.0,201.0,1.0\n-50.0,-50.0,0.0\n")
    cli.main(["--keep-interiors", "--no-cache", "--xml-dir", str(fix), "--out", str(tmp_path / "gta_ls"), "--layout", "t",
              "--start", "105,202,6,0", "--probe-file", str(holes)])
    out = capsys.readouterr().out
    assert "at GTA 111.0, 201.0" in out and "at GTA -50.0, -50.0" in out


def test_probe_lists_surfaces_exactly_at_the_spot(capsys):
    b = bulk._Builder()
    b.add("ground_0.ybn.xml", [Tri((0, 0, 28), (20, 0, 28), (0, 20, 28), "CONCRETE")])
    b.add("bridge_0.ybn.xml", [Tri((0, 0, 42), (20, 0, 42), (0, 20, 42), "TARMAC")])
    probe.report(b.soup(), 5, 5, check_filters=False, z=36)
    out = capsys.readouterr().out
    assert "car was at z 36.0" in out
    assert out.index("z   42.00") < out.index("z   28.00")
    assert "the car fell from about here" in out
    probe.report(b.soup(), 50, 50, check_filters=False)
    assert "0 collision file(s)" in capsys.readouterr().out


def test_probe_radius_finds_neighbouring_pieces(capsys):
    b = bulk._Builder()
    b.add("here_0.ybn.xml", [Tri((0, 0, 28), (2, 0, 28), (0, 2, 28), "CONCRETE")])
    b.add("next_door@1", [Tri((20, 0, 28), (24, 0, 28), (20, 4, 28), "CONCRETE")])  # 20 m away
    probe.report(b.soup(), 1, 1, radius=8, check_filters=False)
    assert "next_door@1" not in capsys.readouterr().out
    probe.report(b.soup(), 1, 1, radius=30, check_filters=False)
    out = capsys.readouterr().out
    assert "next_door@1" in out and "closest" in out


def test_probe_says_what_ac_makes_of_each_surface_and_skips_far_files(capsys):
    b = bulk._Builder()
    b.add("deck_0.ybn.xml", [Tri((0, 0, 30), (20, 0, 30), (0, 20, 30), "TARMAC")])          # faces up
    b.add("under_0.ybn.xml", [Tri((0, 0, 25), (0, 20, 25), (20, 0, 25), "TARMAC")])         # faces down
    b.add("obj:far_prop", [Tri((0, 0, 0), (1, 0, 0), (0, 1, 0), "TARMAC"),
                            Tri((900, 900, 0), (901, 900, 0), (900, 901, 0), "TARMAC")])  # spans the map, far here
    s = b.soup()
    keys = bulk.classify(s, {"TARMAC": "ROAD"}, 0.4)
    probe.report(s, 5, 5, radius=3, check_filters=False, keys=keys)
    out = capsys.readouterr().out
    assert "drivable ROAD" in out and "faces DOWN" in out
    assert "obj:far_prop" not in out and "2 collision file(s)" in out


def test_probe_reads_the_gtac_file_the_track_is_built_from(tmp_path, capsys):
    from tests.test_gtac import write_gtac
    p = tmp_path / "gta_collision.gtac"
    write_gtac(p, [(0, 0, 30), (20, 0, 30), (0, 20, 30)], [(0, 1, 2)], [0], [0], ["SAND_TRACK"], ["obj:path"])
    probe.main(["--collision", str(p), "--at", "5,5"])
    out = capsys.readouterr().out
    assert "SAND_TRACK" in out


def _grid_tris(x0, x1, y0, y1, z, step=1.0):
    import numpy as np
    vs, ts = [], []
    xs = np.arange(x0, x1 + 1e-6, step)
    ys = np.arange(y0, y1 + 1e-6, step)
    for i in range(len(xs) - 1):
        for j in range(len(ys) - 1):
            k = len(vs)
            zz = z(xs[i], ys[j]), z(xs[i + 1], ys[j]), z(xs[i + 1], ys[j + 1]), z(xs[i], ys[j + 1])
            vs += [(xs[i], ys[j], zz[0]), (xs[i + 1], ys[j], zz[1]), (xs[i + 1], ys[j + 1], zz[2]), (xs[i], ys[j + 1], zz[3])]
            ts += [(k, k + 1, k + 2), (k, k + 2, k + 3)]
    return vs, ts


def _scan(tmp_path, capsys, pieces, at="0,0", size="36", names=("TARMAC",)):
    """pieces: (verts, tris, material index, file name); returns the scan's report"""
    from tests.test_gtac import write_gtac
    from surfacegen import roadscan
    verts, tris, mats, files, sources = [], [], [], [], []
    for vs, ts, m, f in pieces:
        if f not in sources:
            sources.append(f)
        off = len(verts)
        verts += vs
        tris += [(a + off, b + off, c + off) for a, b, c in ts]
        mats += [m] * len(ts)
        files += [sources.index(f)] * len(ts)
    p = tmp_path / "c.gtac"
    write_gtac(p, verts, tris, mats, files, list(names), sources)
    roadscan.main(["--collision", str(p), "--at", at, "--size", size, "--step", "0.25"])
    return capsys.readouterr().out


def _count(out, label):
    line = next(l for l in out.splitlines() if l.startswith(label))
    return int(line.split(":", 1)[1].split()[0])


def test_roadscan_finds_steps_holes_and_double_layers(tmp_path, capsys):
    # a flat road 40 m square at z 30 with a 6 cm step across it at x 10, a 2 m hole at x -10, and a thin second
    # layer 8 cm under a patch near y 10
    left_v, left_t = _grid_tris(-20, 10, -20, 20, lambda x, y: 30.0)
    right_v, right_t = _grid_tris(10, 20, -20, 20, lambda x, y: 30.06)  # a 6 cm step up at x 10
    keep = [t for t in left_t if not all(-11 <= left_v[i][0] <= -9 and -1 <= left_v[i][1] <= 1 for i in t)]
    lay_v, lay_t = _grid_tris(0, 4, 8, 12, lambda x, y: 29.92)  # 8 cm under (closer ones the build welds away)
    out = _scan(tmp_path, capsys, [(left_v, keep, 0, "cs3_bridge.ybn"), (right_v, right_t, 0, "cs3_bridge.ybn"),
                                   (lay_v, lay_t, 0, "cs3_bridge_deck.ybn")])
    assert _count(out, "bumps on the road") > 0
    assert any("at 10." in l or "at 9.8" in l or "at 10.1" in l for l in out.splitlines())  # where the step is
    assert _count(out, "gaps in the road") > 0
    assert _count(out, "double layers on the road") > 0
    assert "GTA collision at the worst spots" in out


def test_roadscan_a_bridge_over_a_valley_is_not_bumps_or_gaps(tmp_path, capsys):
    # its edges drop 12 m to the ground: that's the side of the bridge, not something on the road
    ground_v, ground_t = _grid_tris(-30, 30, -30, 30, lambda x, y: 97.0, step=5.0)
    deck_v, deck_t = _grid_tris(-6, 6, -30, 30, lambda x, y: 109.0, step=2.0)
    out = _scan(tmp_path, capsys, [(ground_v, ground_t, 1, "cs6_09_10.ybn"), (deck_v, deck_t, 0, "lr_deck.ybn")],
                names=("CONCRETE", "MUD_HARD"))
    assert _count(out, "bumps on the road") == 0
    assert _count(out, "gaps in the road") == 0
    assert _count(out, "flat walls in the road") == 0


def test_roadscan_double_sided_deck_is_road_and_a_down_facing_patch_shows_as_flat_walls(tmp_path, capsys):
    ground_v, ground_t = _grid_tris(-30, 30, -30, 30, lambda x, y: 97.0, step=5.0)
    deck_v, deck_t = _grid_tris(-6, 6, -20, 20, lambda x, y: 109.0, step=2.0)
    both = [t for a, b, c in deck_t for t in ((a, c, b), (a, b, c))]  # stored both ways, the down one first
    out = _scan(tmp_path, capsys, [(ground_v, ground_t, 1, "cs6_09_10.ybn"), (deck_v, both, 0, "lr_deck.ybn")],
                names=("CONCRETE", "MUD_HARD"))
    assert _count(out, "road cells scanned") > 2000  # the deck is road (36 m x 12 m)
    assert _count(out, "flat walls in the road") == 0
    assert _count(out, "flat walls on top with no road") == 0
    old = next(l for l in out.splitlines() if l.startswith("built the old way"))
    assert "road cells 0," in old  # before the fix the whole deck was a wall
    assert _count(out, "gaps in the road") == 0
    # only facing down there (a joint, round 21 at -797, 2117): it was a wall on the deck, now it's turned up
    patch = [t for t in deck_t if all(-2 <= deck_v[i][0] <= 2 and -2 <= deck_v[i][1] <= 2 for i in t)]
    rest = [t for t in deck_t if t not in patch]
    out = _scan(tmp_path, capsys, [(ground_v, ground_t, 1, "cs6_09_10.ybn"), (deck_v, rest, 0, "lr_deck.ybn"),
                                   (deck_v, [(a, c, b) for a, b, c in patch], 0, "lr_deck.ybn")],
                names=("CONCRETE", "MUD_HARD"))
    assert _count(out, "flat walls in the road") == 0
    old = next(l for l in out.splitlines() if l.startswith("built the old way"))
    assert int(old.split("flat walls in the road ")[1].split(",")[0]) > 0


def test_roadscan_a_crack_across_a_deck_is_closed_and_the_road_below_is_left_out(tmp_path, capsys):
    # round 21, -667, 2451: a gap across the deck down to the ground 12 m below; a dirt road down there isn't the
    # road being scanned (its bumps filled the list)
    ground_v, ground_t = _grid_tris(-30, 30, -30, 30, lambda x, y: 97.0 + 0.3 * math.sin(x), step=1.0)
    a_v, a_t = _grid_tris(-6, 6, -20, 0, lambda x, y: 109.0, step=2.0)
    b_v, b_t = _grid_tris(-6, 6, 0.4, 20.4, lambda x, y: 109.0, step=2.0)  # 40 cm on: the crack
    out = _scan(tmp_path, capsys, [(ground_v, ground_t, 0, "cs6_09_10.ybn"), (a_v, a_t, 0, "lr_deck.ybn"),
                                   (b_v, b_t, 0, "lr_deck.ybn")], at="0,0", names=("CONCRETE",))
    assert _count(out, "gaps in the road") == 0
    assert _count(out, "bumps on the road") == 0  # the bumpy road below isn't this road
    old = next(l for l in out.splitlines() if l.startswith("built the old way"))
    assert int(old.split("gaps in the road ")[1].split(",")[0]) > 0


def _side(x, y0, y1, z0, z1, facing):
    """a vertical strip at x from y0 to y1, z0 to z1, facing +x (facing 1) or -x (-1)"""
    vs = [(x, y0, z0), (x, y1, z0), (x, y1, z1), (x, y0, z1)]
    ts = [(0, 1, 2), (0, 2, 3)] if facing > 0 else [(0, 2, 1), (0, 3, 2)]
    return vs, ts


def test_roadscan_kerbs_and_barriers_at_the_sides_are_not_the_road(tmp_path, capsys):
    # round 26: both bridges' scans showed hundreds of bumps, all on the kerbs, barrier tops and kerb ramps at the
    # sides; the deck itself was smooth. Those are counted apart now.
    ground_v, ground_t = _grid_tris(-30, 30, -30, 30, lambda x, y: 97.0, step=5.0)
    deck_v, deck_t = _grid_tris(-6, 6, -20, 20, lambda x, y: 109.0, step=2.0)
    pieces = [(ground_v, ground_t, 1, "cs6_09_10.ybn"), (deck_v, deck_t, 0, "lr_deck.ybn")]
    for x0, x1, xs, facing in ((-7, -6, -6, 1), (6, 7, 6, -1)):  # 25 cm kerbs, 1 m wide, on both sides
        top_v, top_t = _grid_tris(x0, x1, -20, 20, lambda x, y: 109.25, step=1.0)
        side_v, side_t = _side(xs, -20, 20, 109.0, 109.25, facing)
        pieces += [(top_v, top_t, 0, "lr_deck.ybn"), (side_v, side_t, 0, "lr_deck.ybn")]
    out = _scan(tmp_path, capsys, pieces, names=("CONCRETE", "MUD_HARD"))
    assert _count(out, "bumps on the road") == 0
    assert _count(out, "tilted corner normals on the road") == 0
    edges = next(l for l in out.splitlines() if l.strip().startswith("at the road's edges"))
    assert int(edges.split("bumps")[0].split(":")[1].split()[0]) > 0  # the kerbs' ramps, counted apart


def test_roadscan_another_surface_in_the_road(tmp_path, capsys):
    road_v, road_t = _grid_tris(-15, 15, -15, 15, lambda x, y: 30.0, step=1.0)
    patch = [t for t in road_t if all(-1 <= road_v[i][0] <= 1 and -1 <= road_v[i][1] <= 1 for i in t)]
    rest = [t for t in road_t if t not in patch]
    out = _scan(tmp_path, capsys, [(road_v, rest, 0, "road.ybn"), (road_v, patch, 1, "road.ybn")], size="24",
                names=("TARMAC", "LEAVES"))
    assert _count(out, "other surfaces in the road") > 0
    assert "GRASS" in out


def test_roadscan_runs_at_negative_coordinates(tmp_path, capsys):
    # the user's bridges are at -667,2451 and -797,2117: the scan builds its own --start from them
    from tests.test_gtac import write_gtac
    from surfacegen import roadscan
    verts, tris = _grid_tris(-690, -650, 2430, 2470, lambda x, y: 30.0)
    p = tmp_path / "c.gtac"
    write_gtac(p, verts, tris, [0] * len(tris), [0] * len(tris), ["TARMAC"], ["cs3_bridge.ybn"])
    roadscan.main(["--collision", str(p), "--at", "-667,2451", "--size", "20", "--step", "0.5"])
    out = capsys.readouterr().out
    assert "at GTA -667.0, 2451.0" in out


def test_roadscan_saves_the_area_and_scans_it_again_from_that_file(tmp_path, capsys):
    # round 25: the fixes didn't change these bridges; the area's collision (a small file, kept in work\, never in
    # the repo) lets the scan be run again away from the user's PC
    from tests.test_gtac import write_gtac
    from surfacegen import roadscan
    verts, tris = _grid_tris(-690, -650, 2430, 2470, lambda x, y: 30.0)
    far_v, far_t = _grid_tris(0, 10, 0, 10, lambda x, y: 5.0)  # elsewhere on the map: not saved
    p = tmp_path / "c.gtac"
    off = len(verts)
    write_gtac(p, verts + far_v, tris + [(a + off, b + off, c + off) for a, b, c in far_t],
               [0] * (len(tris) + len(far_t)), [0] * (len(tris) + len(far_t)), ["TARMAC"], ["cs3_bridge.ybn"])
    saved = tmp_path / "bridge.npz"
    roadscan.main(["--collision", str(p), "--at", "-667,2451", "--size", "20", "--step", "0.5", "--save", str(saved)])
    first = capsys.readouterr().out
    assert saved.exists() and "saved" in first
    roadscan.main(["--collision", str(saved), "--at", "-667,2451", "--size", "20", "--step", "0.5"])
    again = capsys.readouterr().out
    assert _count(again, "road cells scanned") == _count(first, "road cells scanned") > 0
    s = bulk.load_cache(saved, "roadscan area")
    assert s is not None and s.verts[:, 0].max() < -600  # only the area
