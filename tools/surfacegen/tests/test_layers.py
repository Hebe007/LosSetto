"""Two road layers close above each other (25 Dec, measured in AC's replay): within one mesh AC's tyres find either one -
the wheels dropped through a bridge's deck onto the layer under it 28% of the time and the car was thrown up again. In
different meshes they always found the upper one. So the layers go into meshes of their own."""
import numpy as np
import pytest

from surfacegen import bulk, cli, layers
from surfacegen.kn5 import read_kn5
from surfacegen.ybn_xml import Tri

TABLE = {"CONCRETE": "ROAD", "GRASS": "GRASS"}


def quad(x0, x1, y0, y1, z, mat="CONCRETE", z1=None):
    """A flat piece facing up, z at y0 and z1 (default the same) at y1."""
    z1 = z if z1 is None else z1
    a, b, c, d = (x0, y0, z), (x1, y0, z), (x1, y1, z1), (x0, y1, z1)
    return [Tri(a, b, c, mat), Tri(a, c, d, mat)]


def strip(x0, x1, y0, y1, z, step=1.0):
    return [t for y in np.arange(y0, y1, step) for t in quad(x0, x1, float(y), float(min(y + step, y1)), z)]


def run(tris, **kw):
    """(corners in AC's axes, triangles, the mesh each goes into)"""
    s = bulk.soup_from_tris(tris)
    m = bulk.build_meshes(s, bulk.classify(s, TABLE, 0.4))
    return m["__verts__"], m["ROAD"], layers.separate(m["__verts__"], m["ROAD"], **kw)


def heights(va, t, x, y):
    """The surfaces at GTA x, y: (height, triangle), from the top."""
    out = []
    for i, ((x1, z1, y1), (x2, z2, y2), (x3, z3, y3)) in enumerate(va[t].astype(float)):
        y1, y2, y3 = -y1, -y2, -y3
        d = (y2 - y3) * (x1 - x3) + (x3 - x2) * (y1 - y3)
        if abs(d) < 1e-9:
            continue
        a = ((y2 - y3) * (x - x3) + (x3 - x2) * (y - y3)) / d
        b = ((y3 - y1) * (x - x3) + (x1 - x3) * (y - y3)) / d
        if min(a, b, 1 - a - b) >= -1e-6:
            out.append((a * z1 + b * z2 + (1 - a - b) * z3, i))
    return sorted(out, reverse=True)


def wrong(va, t, g, spots, within=1.0):
    """Spots where one mesh holds two layers a tyre could mix up."""
    bad = []
    for x, y in spots:
        h = heights(va, t, x, y)
        bad += [(x, y) for i in range(len(h)) for j in range(i) if g[h[i][1]] == g[h[j][1]] and
                0.02 < h[j][0] - h[i][0] < within]
    return bad


def grid(x0, x1, y0, y1, n=17):
    return [(x, y) for x in np.linspace(x0 + .07, x1 - .05, n) for y in np.linspace(y0 + .031, y1 - .097, n)]


def test_a_deck_and_the_layer_under_it_go_into_different_meshes():
    va, t, g = run(strip(0, 8, 0, 20, 10.28) + strip(0, 8, -10, 30, 10.0))
    assert g.max() == 1 and not wrong(va, t, g, grid(0, 8, -10, 30))
    z = va[t][:, :, 1].mean(1)
    assert (g[z > 10.1] == 0).all()  # the road itself stays together


def test_a_small_deck_over_a_big_piece():
    va, t, g = run(quad(-3, 3, -9, 9, 5.4) + quad(-20, 20, -20, 20, 5.0))
    assert g.max() == 1 and not wrong(va, t, g, grid(-20, 20, -20, 20))
    va, t, g = run(quad(-.4, .4, -.4, .4, 5.4) + quad(-20, 20, -20, 20, 5.0))  # hardly there at all
    assert g.max() == 1


def test_three_layers_and_a_layer_that_comes_up_through_the_road():
    va, t, g = run(strip(0, 8, 0, 20, 10.5) + strip(0, 8, 0, 20, 10.3) + strip(0, 8, 0, 20, 10.0))
    assert g.max() == 2 and not wrong(va, t, g, grid(0, 8, 0, 20))
    ramp = [q for y in range(0, 30, 2) for q in quad(0, 8, y, y + 2, 9.0 + y * 0.05, z1=9.0 + (y + 2) * 0.05)]
    va, t, g = run(strip(0, 8, 0, 30, 10.0) + ramp)  # bridge -667, 2451
    assert not wrong(va, t, g, grid(0, 8, 0, 30, 40))


@pytest.mark.parametrize("tris", [
    strip(0, 8, 0, 20, 6.5) + strip(0, 8, 0, 20, 5.0),  # a road you can drive under: too far down to mix up
    quad(0, 8, 0, 20, 5.0, z1=9.0) + quad(0, 8, 20, 40, 9.0) + quad(8, 16, 0, 20, 5.0, z1=9.0),  # slopes, a crest
    quad(0, 8, 0, 20, 5.0)])
def test_ordinary_roads_stay_in_one_mesh(tris):
    assert run(tris)[2].max() == 0


def test_off():
    assert run(strip(0, 8, 0, 20, 5.3) + strip(0, 8, 0, 20, 5.0), clear=0)[2].max() == 0


def test_a_random_heap_of_layers():
    rng = np.random.default_rng(4)
    tris = []
    for _ in range(60):
        x, y, z = rng.uniform(0, 30), rng.uniform(0, 30), rng.uniform(5, 6)
        tris += quad(x, x + rng.uniform(.3, 12), y, y + rng.uniform(.3, 12), z)
    va, t, g = run(tris)
    assert len(wrong(va, t, g, rng.uniform(0, 40, (400, 2)))) <= 2  # slivers under half a metre can be missed


def test_the_track_file_has_them_apart_and_every_triangle_still_in_it(tmp_path):
    s = bulk.soup_from_tris(strip(0, 8, 0, 20, 10.28) + strip(0, 8, -10, 30, 10.0) + quad(-30, 30, -30, 40, 9.8, "GRASS"))
    files = {}
    for clear in ("0", "1"):
        out = tmp_path / clear / "gta_ls"
        a = cli.parser().parse_args(["--collision", "x.gtac", "--out", str(out), "--layout", "t", "--start", "4,5,11,0",
                                     "--weld", "0", "--shared-corners", "--keep-interiors", "--layers-apart", clear])
        cli._build_from_soup(a, s)
        files[clear] = read_kn5(out / "gta_ls_t.kn5")[0]

    def faces(m, top=None):
        return sorted(tuple(sorted(tuple(round(c, 3) for c in m.vertices[i]) for i in m.indices[k:k + 3]))
                      for k in range(0, len(m.indices), 3))
    old, new = files["0"], files["1"]
    assert sorted(old) == ["1GRASS_0", "1ROAD_0"] and sorted(new) == ["1GRASS_0", "1ROAD_0", "1ROAD_1"]
    assert sorted(faces(new["1ROAD_0"]) + faces(new["1ROAD_1"])) == faces(old["1ROAD_0"])
    deck = {round(v[1], 2) for v in new["1ROAD_0"].vertices if v[2] < -0.5 and v[2] > -19.5}
    under = {round(v[1], 2) for v in new["1ROAD_1"].vertices if v[2] < -0.5 and v[2] > -19.5}
    assert deck == {10.28} and under == {10.0}


def test_upright_pieces_a_tyre_never_meets_take_no_mesh():
    road = np.array([[0, 0, 0], [4, 0, 0], [4, 0, 4], [0, 0, 4]], np.float32)
    upright = np.array([[1, .1, 1], [3, .1, 1], [3, .6, 1.002]], np.float32)  # 2 mm wide from above
    sloped = np.array([[1, .1, 2], [3, .1, 2], [3, .6, 3]], np.float32)
    va = np.concatenate([road, upright, sloped])
    g = layers.separate(va, np.array([[0, 1, 2], [0, 2, 3], [4, 5, 6], [7, 8, 9]]))
    assert g[2] == 0 and g[3] == 0
    assert (g[:2] > 0).any()  # (under the sloped one)


def test_the_same_meshes_whatever_the_strips_and_threads(monkeypatch):
    tris = strip(0, 230, 0, 6, 10.) + strip(3, 180, 1, 5, 9.6) + strip(90, 220, 0, 4, 9.2)
    _, _, one = run(tris)
    monkeypatch.setattr(layers, "STRIP", 1000.0)
    monkeypatch.setattr(layers, "WORKERS", 1)
    _, _, other = run(tris)
    assert one.max() == 2 and (one == other).all()
