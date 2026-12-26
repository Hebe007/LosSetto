"""Scan the road surface around one spot of the AC track, built exactly as the track is (round 21: bridges felt
bumpy and slippery). From tools\\surfacegen:
    python -m surfacegen.roadscan --collision ..\\..\\work\\gta_collision.gtac --at -667,2451
Builds a small piece of track around the spot (the same steps and options as layout lite2) into a temp folder,
reads it back and measures the road on a fine grid - only the road (ROAD and KERB on top), not the ground beside
or under it: flat walls in it (the tyres drop through them, the body scrapes on them), gaps a wheel drops into,
other surfaces in it (another grip), bumps and steps, double layers, tilted corner normals (shared corners); with
the worst spots and the GTA collision files and materials exactly there. Only the road you drive on counts (round 26:
the bridges' hundreds of "bumps" were all kerbs, barrier tops and kerb ramps at the sides); what's at its edges is
counted apart (kerbs, barrier tops, kerb ramps, the road's last 2 m)."""
from __future__ import annotations

import argparse
import math
import tempfile
from pathlib import Path

import numpy as np

DRIVABLE = ("ROAD", "KERB", "GRASS", "SAND", "GRAVEL", "SNOW", "ICE")
ROADS = ("ROAD", "KERB")
FLAT_DEG = 30.0  # a WALL face flatter than this lies in the road (a real wall stands up)
LANE_MAX_DEG = 12.0  # the road you drive on is flatter than this (kerb ramps ~22 deg, kerb and barrier sides steeper)
LANE_STEP = 0.1      # ... and goes on from cell to cell without a step this high (a kerb's 15-25 cm is its edge)
EDGE_M = 2.0         # what's this close to its sides counts as the road's edge (kerbs, ledges, the road's end)
AREA_SIG = "roadscan area"  # an area saved with --save


def _rasterize(meshes, x0, y0, n, step):
    """Per grid cell (GTA x, y): every surface there (drivable ones and walls) as (z, face tilt from the corner
    normals in degrees, surface key, face slope in degrees)."""
    cells: dict[tuple[int, int], list] = {}
    for name, m in meshes.items():
        key = name[1:].rsplit("_", 1)[0] if name.startswith("1") else ""
        if key == "ROAD_WALL":
            key = "WALL"
        if (key not in DRIVABLE and key != "WALL") or not m.indices:
            continue
        v = np.array(m.vertices, np.float64)
        nv = np.array(m.normals, np.float64)
        g = np.stack([v[:, 0], -v[:, 2], v[:, 1]], 1)  # AC (x, up, -y) -> GTA (x, y, z)
        gn = np.stack([nv[:, 0], -nv[:, 2], nv[:, 1]], 1)
        idx = np.array(m.indices, np.int64).reshape(-1, 3)
        for a, b, c in idx:
            pa, pb, pc = g[a], g[b], g[c]
            fn = np.cross(pb - pa, pc - pa)
            fl = np.linalg.norm(fn)
            if fl < 1e-9 or abs(fn[2]) < 1e-6:
                continue
            fn /= fl
            if fn[2] < 0:
                fn = -fn
            slope = math.degrees(math.acos(min(1.0, abs(float(fn[2])))))
            if key == "WALL" and slope >= FLAT_DEG:
                continue  # a wall standing up: not in the road
            lo = np.minimum(np.minimum(pa, pb), pc)
            hi = np.maximum(np.maximum(pa, pb), pc)
            i0, i1 = max(0, math.floor((lo[0] - x0) / step)), min(n - 1, math.floor((hi[0] - x0) / step))
            j0, j1 = max(0, math.floor((lo[1] - y0) / step)), min(n - 1, math.floor((hi[1] - y0) / step))
            d = (pb[1] - pc[1]) * (pa[0] - pc[0]) + (pc[0] - pb[0]) * (pa[1] - pc[1])
            if abs(d) < 1e-12:
                continue
            for i in range(i0, i1 + 1):
                x = x0 + (i + 0.5) * step
                for j in range(j0, j1 + 1):
                    y = y0 + (j + 0.5) * step
                    l1 = ((pb[1] - pc[1]) * (x - pc[0]) + (pc[0] - pb[0]) * (y - pc[1])) / d
                    l2 = ((pc[1] - pa[1]) * (x - pc[0]) + (pa[0] - pc[0]) * (y - pc[1])) / d
                    l3 = 1 - l1 - l2
                    if min(l1, l2, l3) < -1e-9:
                        continue
                    z = l1 * pa[2] + l2 * pb[2] + l3 * pc[2]
                    cn = l1 * gn[a] + l2 * gn[b] + l3 * gn[c]
                    cl = np.linalg.norm(cn)
                    tilt = math.degrees(math.acos(max(-1.0, min(1.0, abs(float(np.dot(cn / cl, fn))))))) if cl > 1e-9 else 0.0
                    cells.setdefault((i, j), []).append((float(z), tilt, key, slope))
    return cells


def analyze(meshes, x: float, y: float, size: float, step: float) -> dict:
    n = int(size / step)
    x0, y0 = x - size / 2, y - size / 2
    cells = _rasterize(meshes, x0, y0, n, step)
    top = np.full((n, n), np.nan)       # the highest surface (drivable, or a wall lying flat)
    key = np.full((n, n), "", object)
    tilt = np.zeros((n, n))
    slope = np.zeros((n, n))
    second = np.full((n, n), np.nan)    # the next drivable surface under a road
    for (i, j), hits in cells.items():
        hits.sort(key=lambda h: -h[0])
        top[i, j], tilt[i, j], key[i, j], slope[i, j] = hits[0]
        for z, _, k, _ in hits[1:]:
            if k != "WALL" and hits[0][0] - z > 0.004:
                second[i, j] = z
                break
    road = np.isin(key, ROADS)
    # only the road you're on there (a bridge deck, not a road in the valley under it): its height at the spot, then
    # a plane through the road around it (bridges slope), and the road within 1 m of that plane
    ii, jj = np.meshgrid(np.arange(n), np.arange(n), indexing="ij")
    px, py = x0 + (ii + 0.5) * step, y0 + (jj + 0.5) * step
    dist = np.hypot(px - x, py - y)
    near = road & (dist < 4.0)
    plane = np.full((n, n), np.nan)
    if near.any():
        z0 = float(top[near].max())
        sel = road & (dist < 12.0) & (np.abs(top - z0) < 1.5)
        for tol in (1.5, 1.0):
            if sel.sum() >= 3:
                A = np.c_[px[sel] - x, py[sel] - y, np.ones(int(sel.sum()))]
                c, *_ = np.linalg.lstsq(A, top[sel], rcond=None)
                plane = c[0] * (px - x) + c[1] * (py - y) + c[2]
            else:
                plane = np.full((n, n), z0)
            sel = road & (np.abs(top - plane) < tol)
        road = sel
    else:
        road = np.zeros((n, n), bool)
    lanes = _lanes(road, top, slope, dist, max(1, int(2.0 / step)), step)
    # its middle: with what's in it (holes, cracks, patches up to 2 m), but not within EDGE_M of its sides (the
    # square's own border isn't a side)
    from scipy import ndimage
    grown = ndimage.binary_dilation(lanes, iterations=max(1, int(1.0 / step)))
    closed = ndimage.binary_fill_holes(ndimage.binary_erosion(grown, iterations=max(1, int(1.0 / step)), border_value=1))
    middle = ndimage.binary_erosion(closed, iterations=max(1, int(EDGE_M / step)), border_value=1)
    at_band = np.isfinite(plane) & (np.abs(np.nan_to_num(top, nan=-1e9) - plane) < 1.0)
    pos = lambda i, j: (round(x0 + (i + 0.5) * step, 2), round(y0 + (j + 0.5) * step, 2))
    out = {"cells": int(road.sum()), "lanes": int(lanes.sum()), "share": {}, "walls": [], "lone_walls": 0, "gaps": [],
           "other": [], "bumps": [], "layers": [], "tilts": [],
           "level": float(plane[n // 2, n // 2]) if np.isfinite(plane).all() else None}
    # cells between road on both sides (along x or y, within 2 m, at about the same height): the road's level there
    reach = max(1, int(2.0 / step))

    def side(i, j, di, dj):
        for k in range(1, reach + 1):
            a, b = i + di * k, j + dj * k
            if not (0 <= a < n and 0 <= b < n):
                return None
            if road[a, b]:
                return top[a, b]
        return None

    level = np.full((n, n), np.nan)
    for i in range(n):
        for j in range(n):
            if road[i, j]:
                continue
            for di, dj in ((1, 0), (0, 1), (1, 1), (1, -1)):
                p1, p2 = side(i, j, di, dj), side(i, j, -di, -dj)
                if p1 is not None and p2 is not None and abs(p1 - p2) < 0.3:
                    level[i, j] = (p1 + p2) / 2
                    break
    def road_near(i, j, z):  # road within 2 m on any side, at about this height
        for di in range(-reach, reach + 1):
            for dj in range(-reach, reach + 1):
                a, b = i + di, j + dj
                if 0 <= a < n and 0 <= b < n and road[a, b] and abs(top[a, b] - z) < 0.3:
                    return True
        return False

    for i, j in zip(*np.nonzero((key == "WALL") & at_band)):  # a wall lying flat on top: the tyres drop through it
        if np.isfinite(level[i, j]) or road_near(i, j, top[i, j]):
            out["walls"].append((0.0, pos(i, j)))
        else:
            out["lone_walls"] += 1
    for i, j in zip(*np.nonzero(np.isfinite(level))):
        lv, z = level[i, j], top[i, j]
        if np.isfinite(z) and abs(z - lv) < 0.3:
            if key[i, j] != "WALL":
                out["other"].append((0.0, pos(i, j), key[i, j]))  # grass, gravel ... in the road: another grip
        elif not np.isfinite(z) or z < lv:
            out["gaps"].append((float(lv - z) if np.isfinite(z) else 99.0, pos(i, j)))  # nothing, or far below
    at_level = int(road.sum()) + len(out["walls"]) + len(out["other"])
    for k in ROADS + ("WALL",) + DRIVABLE[2:]:
        c = int((key[road] == k).sum()) if k in ROADS else sum(1 for o in out["walls" if k == "WALL" else "other"]
                                                                 if k == "WALL" or o[2] == k)
        if c:
            out["share"][k] = 100.0 * c / max(at_level, 1)
    # bumps and steps on the road: the surface bending more than 2 cm over half a metre between road cells (a
    # straight slope bends nothing; the drop at a road's edge or a bridge's side isn't on the road)
    for axis in (0, 1):
        nxt, prv = np.roll(top, -1, axis), np.roll(top, 1, axis)
        both = road & np.roll(road, -1, axis) & np.roll(road, 1, axis) & (np.abs(nxt - top) < 0.5) & (np.abs(prv - top) < 0.5)
        if axis == 0:
            both[[0, -1], :] = False
        else:
            both[:, [0, -1]] = False
        d2 = np.where(both, np.abs(nxt - 2 * top + prv), 0.0)
        on = middle & lanes & np.roll(lanes, -1, axis) & np.roll(lanes, 1, axis)
        for i, j in zip(*np.nonzero(d2 > 0.02)):
            out["bumps"].append((float(d2[i, j]), pos(i, j), bool(on[i, j])))
    # double layers: a second surface just under the road (a wheel can find either)
    for i, j in zip(*np.nonzero(road & np.isfinite(second))):
        gap = float(top[i, j] - second[i, j])
        if gap < 0.5:
            out["layers"].append((gap, pos(i, j)))
    # corner normals tilted against the face (shared corners): the tyres feel a slope that isn't there
    for i, j in zip(*np.nonzero(road & (tilt > 3.0))):
        out["tilts"].append((float(tilt[i, j]), pos(i, j)))
    # what's at the road's edges (kerbs, barrier tops, kerb ramps, the last 2 m, the drop beside) is counted apart
    def where(k, it):
        if k == "bumps":
            return it[2]
        i, j = int((it[1][0] - x0) / step), int((it[1][1] - y0) / step)
        i, j = min(max(i, 0), n - 1), min(max(j, 0), n - 1)
        return bool(middle[i, j] and (lanes[i, j] or k not in ("layers", "tilts")))
    out["edges"] = {}
    for k in ("walls", "gaps", "other", "bumps", "layers", "tilts"):
        on = [it for it in out[k] if where(k, it)]
        out["edges"][k] = len(out[k]) - len(on)
        out[k] = [it[:2] for it in on] if k == "bumps" else on
    for k in ("bumps", "gaps", "tilts"):
        out[k].sort(reverse=True)
    out["layers"].sort()  # the closest first
    return out


def _lanes(road, top, slope, dist, reach, step):
    """The road you drive on: from the road cell nearest the spot, every road cell reached without a steep face
    (kerb ramps, kerb and barrier sides) or a step from one cell to the next; across a gap in it (up to reach cells
    of no road at all) to road at about the same height."""
    n = road.shape[0]
    ok = road & (slope < LANE_MAX_DEG)
    lanes = np.zeros_like(road)
    if not ok.any():
        return lanes
    d = np.where(ok, dist, np.inf)
    start = np.unravel_index(int(np.argmin(d)), d.shape)
    if d[start] > 4.0:
        return lanes
    lanes[start] = True
    todo = [start]
    while todo:
        i, j = todo.pop()
        for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            for k in range(1, reach + 1):
                a, b = i + di * k, j + dj * k
                if not (0 <= a < n and 0 <= b < n):
                    break
                if not road[a, b]:
                    continue  # a gap: look on across it
                if ok[a, b] and not lanes[a, b] and abs(top[a, b] - top[i, j]) < LANE_STEP + 0.15 * (k - 1) * step:
                    lanes[a, b] = True
                    todo.append((a, b))
                break  # the first road there, taken or not
    return lanes


def report(res: dict, soup=None, keys=None) -> str:
    share = ", ".join(f"{k} {v:.0f}%" for k, v in res["share"].items())
    lv = f", the road at height {res['level']:.1f} there" if res.get("level") is not None else ""
    about = "; ".join(t for t in (share + lv, f"the road you drive on {res.get('lanes', 0)}") if t)
    lines = [f"road cells scanned: {res['cells']} ({about})"]
    names = {"walls": "flat walls in the road (the tyres drop through them)",
             "gaps": "gaps in the road (a wheel drops in)",
             "other": "other surfaces in the road (another grip)",
             "bumps": "bumps on the road (> 2 cm over 0.5 m)",
             "layers": "double layers on the road (a 2nd surface < 50 cm under it)",
             "tilts": "tilted corner normals on the road (> 3 deg)"}
    worst = []
    for k in ("walls", "gaps", "other", "bumps", "layers", "tilts"):
        items = res[k]
        head = f"{names[k]}: {len(items)}"
        if k == "layers" and items:
            g = [v for v, _ in items]
            head += (f" (under 2 cm {sum(v < 0.02 for v in g)}, 2-10 cm {sum(0.02 <= v < 0.1 for v in g)},"
                     f" 10-50 cm {sum(v >= 0.1 for v in g)})")
        lines.append(head)
        if k == "walls":
            lines.append(f"flat walls on top with no road beside them: {res['lone_walls']}")
        for it in items[:6]:
            v, (px, py) = it[0], it[1]
            extra = {"walls": "", "gaps": f"   {v:.2f} m down" if v < 99 else "   nothing under it",
                     "other": f"   {it[2] if len(it) > 2 else ''}", "bumps": f"   {v:.3f} m",
                     "layers": f"   {v:.3f} m under", "tilts": f"   {v:.1f} deg"}[k]
            lines.append(f"    at {px}, {py}{extra}")
        if k in ("walls", "gaps", "other", "bumps"):
            worst += [it[1] for it in items[:2]]
    e = res.get("edges")
    if e:
        lines.append(f"at the road's edges (kerbs, barriers, kerb ramps, its last {EDGE_M:g} m), counted apart: "
                     f"{e['bumps']} bumps, {e['gaps']} gaps, {e['layers']} double layers, {e['tilts']} tilted normals, "
                     f"{e['walls']} flat walls, {e['other']} other surfaces")
    if soup is not None and worst:
        from .probe import surfaces_at
        lines.append("GTA collision at the worst spots (height, material, file):")
        for px, py in worst[:8]:
            lines.append(f"  at {px}, {py}:")
            for z, mat, f, _ in surfaces_at(soup, px, py)[:5]:
                lines.append(f"      z {z:8.2f}  {mat:22s} {f}")
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> None:
    import sys
    from . import bulk, cli
    from .kn5 import read_kn5
    ap = argparse.ArgumentParser(prog="surfacegen.roadscan")
    ap.add_argument("--collision", type=Path, required=True, help="work\\gta_collision.gtac")
    ap.add_argument("--at", required=True, help="GTA x,y (F7 shows it)")
    ap.add_argument("--size", type=float, default=60.0, help="the square scanned (m)")
    ap.add_argument("--step", type=float, default=0.25, help="grid step (m)")
    ap.add_argument("--save", type=Path, default=None,
                    help="also save the area's GTA collision to this file (a few MB, e.g. ..\\..\\work\\bridge1.npz) to send"
                         " for a closer look; --collision takes such a file too")
    a = ap.parse_args(cli.fix_negative_values(sys.argv[1:] if argv is None else argv))
    x, y = (float(v) for v in a.at.split(",")[:2])
    if a.collision.suffix.lower() == ".npz":  # an area saved before (--save)
        soup = bulk.load_cache(a.collision, AREA_SIG)
        if soup is None:
            raise SystemExit(f"{a.collision} isn't an area saved by roadscan --save")
    else:
        soup = bulk.load_gtac(a.collision)
    c = soup.verts[soup.tris].mean(1)
    m = a.size / 2 + 20
    soup = soup.subset((np.abs(c[:, 0] - x) < m) & (np.abs(c[:, 1] - y) < m))  # the area only: quick
    if a.save is not None:
        used = np.unique(soup.tris)  # only the corners of the area's triangles
        remap = np.zeros(len(soup.verts), np.int64)
        remap[used] = np.arange(len(used))
        area = bulk.Soup(soup.verts[used], remap[soup.tris].astype(soup.tris.dtype), soup.mat, soup.file, soup.names,
                         soup.files)
        bulk.save_cache(a.save, area, AREA_SIG)
        print(f"saved the area's collision ({len(area.tris)} triangles) to {a.save}")
    def build(prefer_up: bool):  # prefer_up False: the old way (before the 2 Dec fixes), for comparing
        import functools
        import logging
        dedupe, level = bulk.dedupe, logging.getLogger().level
        bulk.dedupe = functools.partial(dedupe, prefer_up=prefer_up)
        logging.getLogger().setLevel(logging.ERROR)  # the build's notes are about the whole map, not this piece
        try:
            with tempfile.TemporaryDirectory() as tmp:
                out = Path(tmp) / "gta_ls"
                # the same steps and options as layout lite2
                b = cli.parser().parse_args(["--collision", str(a.collision), "--out", str(out), "--layout", "scan",
                                             f"--start={x},{y},500,0", "--step-height", "0.4", "--shared-corners"]
                                            + ([] if prefer_up else ["--keep-inverted", "--crack-gap", "0", "--layers-apart", "0"]))
                cli._build_from_soup(b, soup)
                return read_kn5(out / "gta_ls_scan.kn5")[0]
        finally:
            bulk.dedupe = dedupe
            logging.getLogger().setLevel(level)

    print(f"at GTA {x}, {y} ({a.size:.0f} m square, {a.step} m grid, built like layout lite2)")
    print(report(analyze(build(True), x, y, a.size, a.step), soup))
    old = analyze(build(False), x, y, a.size, a.step)  # round 21's bridges: decks stored both ways became walls
    print(f"built the old way (before the 2 Dec fixes): road cells {old['cells']}, flat walls in the road "
          f"{len(old['walls'])}, flat walls with no road beside them {old['lone_walls']}, gaps in the road "
          f"{len(old['gaps'])}")


if __name__ == "__main__":
    main()
