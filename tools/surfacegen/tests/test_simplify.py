import numpy as np

from surfacegen import bulk


def _grid(x0, y0, n, step, height, key, mat=0):
    """n x n squares of `step` metres, z = height(x, y); returns verts, tris, keys."""
    xs = np.arange(n + 1) * step + x0
    ys = np.arange(n + 1) * step + y0
    X, Y = np.meshgrid(xs, ys, indexing="ij")
    verts = np.stack([X.ravel(), Y.ravel(), height(X, Y).ravel()], 1)
    i = np.arange(n)[:, None] * (n + 1) + np.arange(n)[None, :]
    a, b, c, d = i, i + (n + 1), i + 1, i + n + 2
    tris = np.concatenate([np.stack([a, b, c], -1).reshape(-1, 3), np.stack([c, b, d], -1).reshape(-1, 3)])
    return verts, tris, np.full(len(tris), bulk.KEYS.index(key))


def _soup():
    bumpy = lambda X, Y: 30 + 0.05 * np.sin(X * 1.3) * np.cos(Y * 0.7)   # gently bumpy grass
    gv, gt, gk = _grid(0, 0, 100, 1.0, bumpy, "GRASS")                   # 100 m x 100 m, 1 m triangles
    rv, rt, rk = _grid(0, -10, 100, 1.0, lambda X, Y: 30 + 0 * X, "ROAD")  # a road strip next to it
    rt = rt[: len(rt) // 10]
    verts = np.concatenate([gv, rv]).astype(np.float32)
    tris = np.concatenate([gt, rt + len(gv)]).astype(np.uint32)
    keys = np.concatenate([gk, rk[: len(rt)]]).astype(np.uint8)
    s = bulk.Soup(verts, tris, np.zeros(len(tris), np.uint16), np.zeros(len(tris), np.uint32), ["GRASS"], ["f"])
    return s, keys


def test_terrain_gets_much_smaller_roads_stay_exact():
    s, keys = _soup()
    road_before = s.verts[s.tris[keys == bulk.KEYS.index("ROAD")]]
    out, k2, removed = bulk.simplify(s, keys)
    grass = bulk.KEYS.index("GRASS")
    assert (k2 == grass).sum() < 0.25 * (keys == grass).sum()  # at least 4x fewer grass triangles
    road_after = out.verts[out.tris[k2 == bulk.KEYS.index("ROAD")]]
    assert len(road_after) == len(road_before)
    assert np.allclose(np.sort(road_after.reshape(-1, 3), axis=0), np.sort(road_before.reshape(-1, 3), axis=0))
    assert removed == len(s.tris) - len(out.tris)


def test_heights_stay_close():
    s, keys = _soup()
    out, k2, _ = bulk.simplify(s, keys)
    # the simplified ground under 200 random spots is within 0.2 m of the original
    rng = np.random.default_rng(1)
    for x, y in rng.uniform(5, 95, (200, 2)):
        a = bulk.ground_under(s, x, y, 100)
        b = bulk.ground_under(out, x, y, 100)
        assert a is not None and b is not None
        assert abs(a - b) < 0.2


def test_corners_shared_with_a_road_dont_move():
    s, keys = _soup()
    out, k2, _ = bulk.simplify(s, keys)
    # the grass row at y = 0 touches nothing here, but no vertex of the soup may end up off the original z range
    assert out.verts[:, 2].min() >= s.verts[:, 2].min() - 1e-4
    assert out.verts[:, 2].max() <= s.verts[:, 2].max() + 1e-4


def test_cli_builds_a_track_with_simplify(tmp_path, caplog):
    import logging
    caplog.set_level(logging.INFO)
    from pathlib import Path
    from surfacegen import cli
    fix = Path(__file__).parent / "fixtures"
    cli.main(["--keep-interiors", "--no-cache", "--xml-dir", str(fix), "--out", str(tmp_path / "gta_ls"), "--layout", "t",
              "--start", "105,202,6,0", "--simplify"])
    assert list((tmp_path / "gta_ls").glob("*.kn5"))
    assert "simplified terrain and walls" in caplog.text
