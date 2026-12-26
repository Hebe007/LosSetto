"""Road layers close above each other: into meshes of their own.

GTA often stores a bridge's deck and the road over it as two surfaces, 3-60 cm apart. AC's tyres look down with a ray
and take the highest surface of all the meshes they meet, but within ONE mesh whichever they come across: in the
replay of 25 Dec the wheels dropped onto the lower one 28% of the time (505 of 1821) where both were in one mesh, and
never where they weren't (0 of 119), and the car was thrown up again. Nothing is moved, cut or taken out here."""
from __future__ import annotations

import os
from concurrent.futures import ThreadPoolExecutor

import numpy as np

LAYERS_APART = 1.0   # m: layers up to this far above each other (the tyres reached ~0.6 m down)
SAME = 0.01          # m: closer than this it's one surface
MOST = 8             # meshes deep; whatever is stacked higher than that (never seen) shares the last one
LATTICE = 0.5        # m: where to look for two layers
CELL = 0.5           # m: the grid that finds the surfaces at a point
CROWD = 200          # triangles in a cell: above this it's looked at on a fine lattice, not triangle by triangle
FINE = 5             # that lattice: this many points along a cell's side
COARSE = 2.0         # m: cells around the places with two layers
STRIP = 100.0        # m of the map at a time (memory: about 0.5 GB each in the city)
WORKERS = 6          # strips at once (NumPy lets threads work side by side; more hardly helps)
AT_ONCE = 200_000    # points at a time (blocks of many MB cost more to fetch than to work out)
THIN = 0.01          # m: steep pieces narrower than this from above are left out, a tyre looking down never meets them
_SAMPLES = np.array([[1, 1, 1], [2.94, .03, .03], [.03, 2.94, .03], [.03, .03, 2.94]]) / 3  # middle, corners just inside


def _spans(count: np.ndarray):
    """For counts [2, 0, 3]: which item each entry belongs to [0 0 2 2 2] and its number in it [0 1 0 1 2]."""
    who = np.repeat(np.arange(len(count)), count)
    first = np.cumsum(count) - count
    return who, np.arange(len(who)) - first[who]


def _parts(count: np.ndarray, most: int):
    """Slices of items whose counts add up to about `most`."""
    at = np.cumsum(count)
    i = 0
    while i < len(count):
        j = max(i + 1, int(np.searchsorted(at, (at[i - 1] if i else 0) + most, "right")))
        yield slice(i, j)
        i = j


def _width(v: np.ndarray) -> np.ndarray:
    """How wide each triangle is seen from above, across its longest side (x y)."""
    s = v[:, [1, 2, 0], :2] - v[:, :, :2]
    longest = np.sqrt((s ** 2).sum(2).max(1))
    return np.abs(s[:, 0, 0] * s[:, 1, 1] - s[:, 0, 1] * s[:, 1, 0]) / np.maximum(longest, 1e-9)


class _Faces:
    """Triangles (k, 3, 3), x y up, seen from above: is a point inside one, and how high is it there."""

    def __init__(self, v: np.ndarray):
        a, b, c = v[:, 0], v[:, 1], v[:, 2]
        d = (b[:, 1] - c[:, 1]) * (a[:, 0] - c[:, 0]) + (c[:, 0] - b[:, 0]) * (a[:, 1] - c[:, 1])
        self.ok = np.abs(d) > 1e-9
        d = np.where(self.ok, d, 1)
        self.m = np.stack([(b[:, 1] - c[:, 1]) / d, (c[:, 0] - b[:, 0]) / d, (c[:, 1] - a[:, 1]) / d,
                           (a[:, 0] - c[:, 0]) / d], 1)
        self.c, self.az, self.bz = c, a[:, 2], b[:, 2]

    def at(self, f, x, y):
        dx, dy = x - self.c[f, 0], y - self.c[f, 1]
        m = self.m[f]
        l1, l2 = m[:, 0] * dx + m[:, 1] * dy, m[:, 2] * dx + m[:, 3] * dy
        l3 = 1 - l1 - l2
        return (self.ok[f] & (l1 >= -1e-5) & (l2 >= -1e-5) & (l3 >= -1e-5),
                l1 * self.az[f] + l2 * self.bz[f] + l3 * self.c[f, 2])


def _stacked(place, z, f, clear):
    """Pairs of triangles f over each other: the same place, SAME..clear m apart. And which entries they came from."""
    # one number per place and height (mm), so one sort does
    order = np.argsort(place * 4_194_304 + np.clip((z + 1000) * 1000, 0, 4_194_303).astype(np.int64))
    place, z, f = place[order], z[order], f[order]
    pairs, which = [np.zeros((0, 2), np.int64)], [np.zeros(0, np.int64)]
    for k in range(1, 4 * MOST):
        close = (place[k:] == place[:-k]) & (z[k:] - z[:-k] <= clear)
        if not close.any():
            break
        at = np.nonzero(close & (z[k:] - z[:-k] >= SAME))[0]
        pairs.append(np.c_[f[at], f[at + k]])
        which.append(order[at])
    return np.concatenate(pairs), np.concatenate(which)


def _on_lattice(v, lo, hi, x0, x1, clear):
    """Pairs of triangles over each other at a lattice point of the strip x0..x1, and those points (x, y)."""
    off = 0.137  # not on GTA's round coordinates
    none = np.zeros((0, 2), np.int64), np.zeros((0, 2))
    i0 = np.ceil((np.maximum(lo[:, 0], x0) - off) / LATTICE).astype(np.int64)
    i1 = np.ceil((np.minimum(hi[:, 0], x1) - off) / LATTICE).astype(np.int64)  # the strip's end belongs to the next
    j0 = np.ceil((lo[:, 1] - off) / LATTICE).astype(np.int64)
    j1 = np.floor((hi[:, 1] - off) / LATTICE).astype(np.int64) + 1
    nx, ny = np.maximum(i1 - i0, 0), np.maximum(j1 - j0, 0)
    some = np.nonzero(nx * ny)[0]
    if not len(some):
        return none
    faces = _Faces(v[some])
    i0, j0, nx, n = i0[some], j0[some], nx[some], (nx * ny)[some]
    ki, kj, kz, kf = [], [], [], []
    for part in _parts(n, AT_ONCE):
        who, k = _spans(n[part])
        who += part.start
        i, j = i0[who] + k % nx[who], j0[who] + k // nx[who]
        ok, z = faces.at(who, i * LATTICE + off, j * LATTICE + off)
        ki.append(i[ok]); kj.append(j[ok]); kz.append(z[ok]); kf.append(some[who[ok]])
    i, j, z, f = np.concatenate(ki), np.concatenate(kj), np.concatenate(kz), np.concatenate(kf)
    if len(i) < 2:
        return none
    pairs, which = _stacked((i - i.min()) * int(j.max() - j.min() + 1) + (j - j.min()), z, f, clear)
    return pairs, np.c_[i[which], j[which]] * LATTICE + off


class _Marked:
    """Coarse cells with two layers in or right beside them; tells quickly whether a box touches one."""

    def __init__(self, pts, lo, hi):
        self.at0 = np.floor(lo / COARSE) - 2
        nx, ny = (np.floor(hi / COARSE) - self.at0 + 4).astype(int)
        g = np.zeros((nx, ny), bool)
        g[tuple((np.floor(pts / COARSE) - self.at0).astype(int).T)] = True
        w = g.copy()
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                w |= np.roll(np.roll(g, dx, 0), dy, 1)
        self.sum = np.zeros((nx + 1, ny + 1), np.int32)
        self.sum[1:, 1:] = np.cumsum(np.cumsum(w, 0, dtype=np.int32), 1, dtype=np.int32)

    def touches(self, lo, hi):
        most = np.array(self.sum.shape) - 1
        a = np.clip(np.floor(lo / COARSE) - self.at0, 0, most).astype(int)
        b = np.clip(np.floor(hi / COARSE) - self.at0 + 1, 0, most).astype(int)
        s = self.sum
        return s[b[:, 0], b[:, 1]] - s[a[:, 0], b[:, 1]] - s[b[:, 0], a[:, 1]] + s[a[:, 0], a[:, 1]] > 0


def _at_samples(v, clear):
    """Pairs of triangles over each other at one's middle or corners (small ones miss the lattice). Where very many
    lie in one cell (a few finely made objects; that took nearly all the time) on a fine lattice instead."""
    faces = _Faces(v)
    low, high = v[:, :, 2].min(1) - clear, v[:, :, 2].max(1) + clear
    lo, hi = (np.floor(f(v[:, :, :2], axis=1) / CELL).astype(np.int64) for f in (np.min, np.max))
    x0, y0 = lo.min(0)
    wide = int(hi[:, 1].max() - y0 + 1)
    nx, ny = (hi - lo + 1).T
    cells, of = [], []
    for part in _parts(nx * ny, AT_ONCE):
        who, k = _spans((nx * ny)[part])
        who += part.start
        cells.append((lo[who, 0] + k % nx[who] - x0) * wide + lo[who, 1] + k // nx[who] - y0)
        of.append(who.astype(np.int32))
    cells, of = np.concatenate(cells), np.concatenate(of)
    order = np.argsort(cells)
    cells, of = cells[order], of[order]
    pairs = [np.zeros((0, 2), np.int64)]
    start = np.nonzero(np.r_[True, cells[1:] != cells[:-1]])[0]
    held = np.diff(np.r_[start, len(cells)])
    start, held = start[held > CROWD], held[held > CROWD]
    fine = (np.arange(FINE) + 0.537) / FINE  # (not on round coordinates)
    px, py = np.repeat(fine, FINE), np.tile(fine, FINE)
    for part in _parts(held * len(px), AT_ONCE):
        who, k = _spans(held[part])
        e = start[part][who] + k
        face, point = np.repeat(of[e], len(px)), np.tile(np.arange(len(px)), len(e))
        cell = np.repeat(cells[e], len(px))
        ok, z = faces.at(face, (cell // wide + x0 + px[point]) * CELL, (cell % wide + y0 + py[point]) * CELL)
        pairs.append(_stacked((np.repeat(who, len(px)) * len(px) + point)[ok], z[ok], face[ok], clear)[0])
    for w in _SAMPLES:
        p = np.einsum("i,kij->kj", w, v)
        c = ((np.floor(p[:, 0] / CELL) - x0) * wide + np.floor(p[:, 1] / CELL) - y0).astype(np.int64)
        first = np.searchsorted(cells, c, "left")
        n = np.searchsorted(cells, c, "right") - first
        n[n > CROWD] = 0  # (done above)
        for part in _parts(n, AT_ONCE):
            who, k = _spans(n[part])
            who += part.start
            face, z = of[first[who] + k], p[who, 2]
            near = np.nonzero((high[face] >= z) & (low[face] <= z) & (face != who))[0]  # (quick: most are far off)
            who, face, z = who[near], face[near], z[near]
            ok, zz = faces.at(face, p[who, 0], p[who, 1])
            d = np.abs(zz - z)
            ok &= (d >= SAME) & (d <= clear)
            pairs.append(np.c_[who[ok], face[ok]])
    return np.concatenate(pairs)


def _colour(n: int, a: np.ndarray, b: np.ndarray, height: np.ndarray) -> np.ndarray:
    """(n,) a number for each so that no pair (a, b) shares one; the highest get 0 first."""
    out = np.zeros(n, np.uint8)
    rank = np.empty(n, np.int64)
    rank[np.argsort(-height, kind="stable")] = np.arange(n)
    shuffled = np.random.default_rng(1).permutation(n)
    left = np.zeros(n, bool)
    left[a] = left[b] = True
    for number in range(MOST):
        free, mine = left.copy(), np.zeros(n, bool)
        ea, eb, r, turn = a, b, rank, 0
        while free.any():
            keep = free[ea] & free[eb]
            ea, eb = ea[keep], eb[keep]
            beaten = np.zeros(n, bool)
            beaten[np.where(r[ea] > r[eb], ea, eb)] = True
            won = free & ~beaten
            mine |= won
            free &= ~won
            free[eb[won[ea]]] = False  # what's over or under it can't have the same number
            free[ea[won[eb]]] = False
            turn += 1
            if turn == 20:
                r = shuffled  # long chains (stairs): by chance goes quicker
        out[mine] = number
        left &= ~mine
        if not left.any():
            return out
        keep = left[a] & left[b]
        a, b = a[keep], b[keep]
        out[left] = number + 1  # (what still shares one after MOST rounds shares the last)
    out[left] = MOST - 1
    return out


def separate(va: np.ndarray, t: np.ndarray, clear: float = LAYERS_APART) -> np.ndarray:
    """(m,) uint8: the mesh each triangle of one surface kind should go into, so that no mesh holds two layers up to
    `clear` m above each other. va: corners in AC's axes (y up); t: (m, 3) triangles."""
    out = np.zeros(len(t), np.uint8)
    if clear <= 0 or len(t) < 2:
        return out
    x = va[:, 0][t]
    lo_x, hi_x = x.min(1), x.max(1)
    del x
    corners = lambda f: va[t[f]][:, :, [0, 2, 1]].astype(np.float64)  # x, z, height

    def strip(x0):
        here = np.nonzero((hi_x >= x0) & (lo_x < x0 + STRIP))[0]
        if len(here) < 2:
            return []
        v = corners(here)
        wide = _width(v) >= THIN
        here, v = here[wide], v[wide]
        if len(here) < 2:
            return []
        lo, hi = v[:, :, :2].min(1), v[:, :, :2].max(1)
        pairs, spots = _on_lattice(v, lo, hi, x0, x0 + STRIP, clear)
        if not len(pairs):
            return []
        near = np.nonzero(_Marked(spots, lo.min(0), hi.max(0)).touches(lo, hi))[0]
        return [here[pairs], here[near[_at_samples(v[near], clear)]]]

    strips = np.arange(np.floor(lo_x.min() / STRIP) * STRIP, hi_x.max() + 1, STRIP)
    with ThreadPoolExecutor(min(WORKERS, os.cpu_count() or 1)) as pool:
        found = [pairs for got in pool.map(strip, strips) for pairs in got]
    if not found:
        return out
    p = np.concatenate(found).astype(np.int64)
    p = np.unique(np.minimum(p[:, 0], p[:, 1]) * len(t) + np.maximum(p[:, 0], p[:, 1]))
    a, b = p // len(t), p % len(t)
    of, at = np.unique(np.concatenate([a, b]), return_inverse=True)  # only the ones with something over or under them
    out[of] = _colour(len(of), at[:len(a)], at[len(a):], va[:, 1][t[of]].mean(1))
    return out
