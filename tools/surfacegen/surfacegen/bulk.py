"""NumPy pipeline for big maps: the same track as the pure-Python path (surfaces.py + kn5.py), but triangles live
in flat arrays instead of one Python object each, so the full GTA map fits in a few GB and runs in minutes.
What was read can be cached, so later runs (other materials, kerb height, ...) skip the XML entirely."""
from __future__ import annotations

import hashlib
import json
import logging
import math
import struct
from dataclasses import dataclass, replace
from pathlib import Path

import numpy as np

from . import kn5 as _k
from .surfaces import WALL_SLOPE_DEG, material_key
from .ybn_xml import Tri, read_ybn_xml

log = logging.getLogger(__name__)

KEYS = ("ROAD", "KERB", "GRASS", "SAND", "GRAVEL", "SNOW", "ICE", "WALL", "NONE")  # NONE = left out
WALL = KEYS.index("WALL")
CACHE_VERSION = 1


@dataclass
class Soup:
    verts: np.ndarray   # (n, 3) float32, GTA space
    tris: np.ndarray    # (m, 3) uint32 indices into verts
    mat: np.ndarray     # (m,) uint16 index into names
    file: np.ndarray    # (m,) uint32 index into files
    names: list[str]    # material names
    files: list[str]    # file names

    def subset(self, mask: np.ndarray) -> "Soup":
        return Soup(self.verts, self.tris[mask], self.mat[mask], self.file[mask], self.names, self.files)


# ---------- building a soup ----------

class _Builder:
    def __init__(self):
        self.verts, self.tris, self.mat, self.file = [], [], [], []
        self.names: dict[str, int] = {}
        self.files: list[str] = []
        self.nverts = 0

    def add(self, file_name: str, tris: list[Tri]) -> None:
        fid = len(self.files)
        self.files.append(file_name)
        if not tris:
            return
        index: dict[tuple, int] = {}
        vs, ts, ms = [], [], []
        for t in tris:
            row = []
            for p in (t.a, t.b, t.c):
                i = index.get(p)
                if i is None:
                    i = index[p] = len(vs)
                    vs.append(p)
                row.append(i + self.nverts)
            ts.append(row)
            ms.append(self.names.setdefault(t.material, len(self.names)))
        self.verts.append(np.asarray(vs, np.float32))
        self.tris.append(np.asarray(ts, np.uint32))
        self.mat.append(np.asarray(ms, np.uint16))
        self.file.append(np.full(len(ts), fid, np.uint32))
        self.nverts += len(vs)

    def soup(self) -> Soup:
        cat = lambda xs, shape, dt: np.concatenate(xs) if xs else np.zeros(shape, dt)
        return Soup(cat(self.verts, (0, 3), np.float32), cat(self.tris, (0, 3), np.uint32),
                    cat(self.mat, (0,), np.uint16), cat(self.file, (0,), np.uint32),
                    list(self.names), self.files)


def soup_from_tris(tris: list[Tri], file_name: str = "tris") -> Soup:
    b = _Builder()
    b.add(file_name, tris)
    return b.soup()


def read_files(files: list[Path], material_names: list[str] | None) -> Soup:
    b = _Builder()
    for i, f in enumerate(files, 1):
        b.add(f.name, read_ybn_xml(f, material_names))
        if i % 200 == 0:
            log.info("  read %d / %d files", i, len(files))
    return b.soup()


# ---------- cache ----------

def signature(files: list[Path], materials_dat: Path | None) -> str:
    h = hashlib.sha256(str(CACHE_VERSION).encode())
    for p in sorted(files) + ([materials_dat] if materials_dat else []):
        st = p.stat()
        h.update(f"{p}|{st.st_size}|{int(st.st_mtime)}\n".encode())
    return h.hexdigest()


def save_cache(path: Path, soup: Soup, sig: str) -> None:
    meta = json.dumps({"sig": sig, "names": soup.names, "files": soup.files})
    tmp = Path(str(path) + ".tmp")
    with open(tmp, "wb") as fh:
        np.savez(fh, verts=soup.verts, tris=soup.tris, mat=soup.mat, fileid=soup.file,
                 meta=np.frombuffer(meta.encode(), np.uint8))
    tmp.replace(path)  # a crash mid-write never leaves a broken cache behind


def load_cache(path: Path, sig: str) -> Soup | None:
    try:
        with np.load(path) as z:
            meta = json.loads(bytes(z["meta"]).decode())
            if meta.get("sig") != sig:
                return None
            return Soup(z["verts"], z["tris"], z["mat"], z["fileid"], meta["names"], meta["files"])
    except (OSError, ValueError, KeyError, EOFError):
        return None


# ---------- per-file checks ----------

def file_boxes(s: Soup) -> tuple[np.ndarray, np.ndarray]:
    """Per file: min and max corner (GTA space); files without triangles get inf/-inf."""
    n = len(s.files)
    lo = np.full((n, 3), np.inf, np.float32)
    hi = np.full((n, 3), -np.inf, np.float32)
    if not len(s.tris):
        return lo, hi
    if np.all(s.file[1:] >= s.file[:-1]):
        # Fast path (fresh read or cache): each file's triangles are contiguous, so reduce per run of file ids.
        starts = np.flatnonzero(np.r_[True, s.file[1:] != s.file[:-1]])
        ids = s.file[starts]
        for k in range(3):
            v = s.verts[s.tris[:, k]]
            lo[ids] = np.minimum(lo[ids], np.minimum.reduceat(v, starts))
            hi[ids] = np.maximum(hi[ids], np.maximum.reduceat(v, starts))
        return lo, hi
    for k in range(3):
        v = s.verts[s.tris[:, k]]
        np.minimum.at(lo, s.file, v)
        np.maximum.at(hi, s.file, v)
    return lo, hi


def interior_files(s: Soup) -> list[int]:
    """Files that look like interiors stored in local coordinates (see cli.looks_like_interior)."""
    lo, hi = file_boxes(s)
    ok = np.isfinite(lo[:, 0])
    lo, hi = np.where(ok[:, None], lo, 0), np.where(ok[:, None], hi, 0)  # empty files: no inf maths
    c = (lo + hi) / 2
    size = np.maximum(hi[:, 0] - lo[:, 0], hi[:, 1] - lo[:, 1])
    hit = ok & (np.hypot(c[:, 0], c[:, 1]) < 300) & (size < 300) & (lo[:, 2] < 15) & (hi[:, 2] < 40)
    return list(np.nonzero(hit)[0])


# ---------- weld ----------

def weld(s: Soup, tol: float) -> tuple[Soup, int, int]:
    """Snap vertices closer than tol together (each onto the first kept vertex near it, no chaining), then drop
    triangles that collapsed. Returns (soup, vertices merged, triangles dropped)."""
    if tol <= 0 or len(s.tris) == 0:
        return s, 0, 0
    from scipy.spatial import cKDTree

    uniq, inv = np.unique(s.verts, axis=0, return_inverse=True)
    inv = inv.reshape(-1)
    pairs = cKDTree(uniq).query_pairs(tol, output_type="ndarray")
    rep = np.arange(len(uniq))
    if len(pairs):
        pairs = pairs[np.lexsort((pairs[:, 0], pairs[:, 1]))]  # by j, then smallest i first
        r = rep.tolist()
        for i, j in pairs.tolist():
            if r[j] == j and r[i] == i:
                r[j] = i
        rep = np.asarray(r)
    merged = int((rep != np.arange(len(uniq))).sum())
    tris = rep[inv[s.tris]]
    keep = (tris[:, 0] != tris[:, 1]) & (tris[:, 1] != tris[:, 2]) & (tris[:, 0] != tris[:, 2])
    used, local = np.unique(tris[keep], return_inverse=True)
    out = Soup(uniq[used].astype(np.float32), local.reshape(-1, 3).astype(np.uint32), s.mat[keep], s.file[keep],
               s.names, s.files)
    return out, merged, int((~keep).sum())


# ---------- classify ----------

def material_keys(names: list[str], table: dict[str, str]) -> list[str]:
    return [material_key(n, table) for n in names]


def classify(s: Soup, table: dict[str, str], step_height: float) -> np.ndarray:
    """AC surface index (into KEYS) per triangle, with the same rules as surfaces.classify."""
    v = s.verts[s.tris].astype(np.float64)  # (m, 3, 3)
    n = np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0])
    length = np.linalg.norm(n, axis=1)
    steep = np.abs(n[:, 2]) < (math.cos(math.radians(WALL_SLOPE_DEG)) - 1e-9) * length
    height = v[:, :, 2].max(1) - v[:, :, 2].min(1)
    by_mat = np.array([KEYS.index(k) for k in material_keys(s.names, table)] or [0], np.uint8)
    keys = by_mat[s.mat]
    _dusty_dirt_roads(s, keys)
    wall = (length == 0) | (steep & ((height >= step_height) | (keys == WALL)))
    keys[wall] = WALL
    return keys


# GTA paves some dirt roads with "dusty concrete" (round 18: -232, 4122), but it's town paving too. Among off-road
# ground it's a dirt road: in a collision file whose other ground is mostly off-road, it drives like gravel.
DUSTY = ("CONCRETE_DUSTY",)
DUSTY_OFFROAD_SHARE = 0.5


def _dusty_dirt_roads(s: Soup, keys: np.ndarray) -> None:
    dusty_ids = [i for i, n in enumerate(s.names) if n in DUSTY]
    if not dusty_ids or not len(keys):
        return
    dusty = np.isin(s.mat, dusty_ids)
    if not dusty.any():
        return
    offroad = np.isin(keys, [KEYS.index(k) for k in OFFROAD_KEYS])
    other = ~dusty & (keys != KEYS.index("WALL")) & (keys != KEYS.index("NONE"))
    nfiles = int(s.file.max()) + 1
    off_count = np.bincount(s.file[other & offroad], minlength=nfiles)
    all_count = np.bincount(s.file[other], minlength=nfiles)
    mostly_off = off_count > DUSTY_OFFROAD_SHARE * np.maximum(all_count, 1)
    keys[dusty & mostly_off[s.file]] = KEYS.index("GRAVEL")


# ---------- probes ----------

def ground_under(s: Soup, x: float, y: float, below: float) -> float | None:
    v = s.verts[s.tris].astype(np.float64)
    near = ((v[:, :, 0].min(1) <= x) & (v[:, :, 0].max(1) >= x) & (v[:, :, 1].min(1) <= y) & (v[:, :, 1].max(1) >= y))
    v = v[near]
    if not len(v):
        return None
    (x1, y1, z1), (x2, y2, z2), (x3, y3, z3) = (v[:, k].T for k in range(3))
    d = (y2 - y3) * (x1 - x3) + (x3 - x2) * (y1 - y3)
    ok = np.abs(d) > 1e-9
    d = np.where(ok, d, 1)
    l1 = ((y2 - y3) * (x - x3) + (x3 - x2) * (y - y3)) / d
    l2 = ((y3 - y1) * (x - x3) + (x1 - x3) * (y - y3)) / d
    l3 = 1 - l1 - l2
    z = l1 * z1 + l2 * z2 + l3 * z3
    hit = ok & (l1 >= 0) & (l2 >= 0) & (l3 >= 0) & (z <= below)
    return float(z[hit].max()) if hit.any() else None


def coverage(s: Soup, x: float, y: float):
    v = s.verts[s.tris]
    lo, hi = s.verts[np.unique(s.tris)].min(0), s.verts[np.unique(s.tris)].max(0)
    c = v.mean(1)
    nearest = float(np.hypot(c[:, 0] - x, c[:, 1] - y).min())
    return (float(lo[0]), float(lo[1]), float(lo[2]), float(hi[0]), float(hi[1]), float(hi[2])), nearest


# ---------- meshes ----------

@dataclass
class BulkMesh:
    verts: np.ndarray    # (n, 3) float32, AC space
    normals: np.ndarray  # (n, 3) float32
    tris: np.ndarray     # (m, 3) uint32


def _to_ac(v: np.ndarray) -> np.ndarray:
    return np.stack([v[:, 0], v[:, 2], -v[:, 1]], 1).astype(np.float32)


def build_meshes(s: Soup, keys: np.ndarray, bbox_gta=None) -> dict[str, np.ndarray]:
    """Per AC surface: triangle index arrays (into AC-space verts), floors turned to face up."""
    va = _to_ac(s.verts)
    out = {}
    mask_all = np.ones(len(s.tris), bool)
    if bbox_gta:
        c = s.verts[s.tris].mean(1)
        x0, y0, x1, y1 = bbox_gta
        mask_all = ((c[:, 0] >= min(x0, x1)) & (c[:, 0] <= max(x0, x1)) & (c[:, 1] >= min(y0, y1)) & (c[:, 1] <= max(y0, y1)))
    cos_wall = math.cos(math.radians(WALL_SLOPE_DEG))
    downward = np.zeros(len(s.tris), bool)
    a, b, c = va[s.tris[:, 0]], va[s.tris[:, 1]], va[s.tris[:, 2]]
    n = np.cross((b - a).astype(np.float64), (c - a).astype(np.float64))
    # GTA's faces point outwards. One facing down is an underside or ceiling: a barrier for the car's body, never
    # ground (turning it up would put a hidden floor inside every ramp, bump and bridge).
    downward = n[:, 1] < -cos_wall * np.linalg.norm(n, axis=1)
    keys = np.where(downward & (keys != KEYS.index("NONE")), WALL, keys)
    for ki, key in enumerate(KEYS):
        if key == "NONE":
            continue
        t = s.tris[(keys == ki) & mask_all]
        if len(t):
            out[key] = t
    return {"__verts__": va, **out}


def _shared_normals(va: np.ndarray, t: np.ndarray, crease_deg: float) -> BulkMesh:
    """Every corner stored once with the area-weighted average normal of its triangles - except corners across an
    edge sharper than crease_deg (see _with_normals), which keep their own vertex and their face's normal. Built
    one coordinate at a time: the whole map has tens of millions of triangles."""
    fn = np.cross(va[t[:, 1]] - va[t[:, 0]], va[t[:, 2]] - va[t[:, 0]]).astype(np.float64)  # length = 2 x area
    fl = np.linalg.norm(fn, axis=1)
    fu = np.where(fl[:, None] > 0, fn / np.where(fl > 0, fl, 1)[:, None], [0.0, 1.0, 0.0]).astype(np.float32)
    used, local = np.unique(t.reshape(-1), return_inverse=True)
    nv = len(used)

    def per_vertex(face_weight=None, corner_weight=None):  # area-weighted sum of the corners' faces, per vertex
        acc = np.zeros((nv, 3))
        for d in range(3):
            w = np.repeat(fn[:, d] if face_weight is None else fn[:, d] * face_weight, 3)
            if corner_weight is not None:
                w *= corner_weight
            acc[:, d] = np.bincount(local, weights=w, minlength=nv)
        return acc

    def unit(acc, fallback):
        ln = np.linalg.norm(acc, axis=1, keepdims=True)
        return np.where(ln > 0, acc / np.where(ln > 0, ln, 1), fallback)

    # the direction a corner's ground faces: its faces that are ground-like (within 45 degrees of up), else all
    acc = per_vertex(face_weight=(fu[:, 1] >= np.cos(np.radians(45))).astype(np.float64))
    has = np.linalg.norm(acc, axis=1) > 0
    if not has.all():
        acc[~has] = per_vertex()[~has]
    ref = unit(acc, [0.0, 1.0, 0.0]).astype(np.float32)
    del acc
    dot = np.zeros(len(local), np.float32)
    for d in range(3):
        dot += np.repeat(fu[:, d], 3) * ref[local, d]
    keep = dot >= np.cos(np.radians(crease_deg))
    del dot
    normals = unit(per_vertex(corner_weight=keep), ref).astype(np.float32)
    # corners across a sharp edge: their own vertex and facing (one per corner and facing, as unshared)
    idx = local.astype(np.int64)
    split = np.nonzero(~keep)[0]
    verts = va[used]
    if len(split):
        fs = fu[split // 3]
        q = np.clip(np.round(fs * 100).astype(np.int64) + 128, 0, 255)
        code = (local[split].astype(np.int64) << 24) | (q[:, 0] << 16) | (q[:, 1] << 8) | q[:, 2]
        uniq, first, inv = np.unique(code, return_index=True, return_inverse=True)
        idx[split] = nv + inv
        verts = np.concatenate([verts, va[used[local[split[first]]]]])
        normals = np.concatenate([normals, fs[first]])
    return BulkMesh(verts, normals, idx.reshape(-1, 3).astype(np.uint32))


def _with_normals(va: np.ndarray, t: np.ndarray, shared: bool = False, crease_deg: float = 30.0) -> BulkMesh:
    """Vertices with normals for the kn5. Default: a corner is shared only by triangles facing the same way, so each
    keeps its own facing (about 3 vertices per triangle on uneven ground). shared=True: every corner is stored once,
    its normal the area-weighted average of the triangles around it - the same triangles in a far smaller file -
    except across a sharp edge (more than crease_deg): AC's tyres use these normals, and a flat road's corners tilted
    towards a step beside it (a bridge joint, a kerb) throw the car up or stop it dead. Such corners keep their own."""
    if shared:
        return _shared_normals(va, t, crease_deg)
    a, b, c = va[t[:, 0]], va[t[:, 1]], va[t[:, 2]]
    n = np.cross(b - a, c - a).astype(np.float64)
    ln = np.linalg.norm(n, axis=1, keepdims=True)
    n = (n / np.where(ln > 0, ln, 1)).astype(np.float32)
    q = np.clip(np.round(n * 100).astype(np.int64) + 128, 0, 255)
    qq = (q[:, 0] << 16) | (q[:, 1] << 8) | q[:, 2]
    code = (t.astype(np.int64) << 24) | qq[:, None]  # same corner + same facing = shared vertex
    uniq, first, inv = np.unique(code.reshape(-1), return_index=True, return_inverse=True)
    vidx = (uniq >> 24).astype(np.int64)
    normals = np.repeat(n, 3, 0)[first]
    return BulkMesh(va[vidx], normals, inv.reshape(-1, 3).astype(np.uint32))


# ---------- kn5 ----------

def _mesh_node(name: str, m: BulkMesh, visible: bool) -> bytes:
    b = bytearray(struct.pack("<i", _k.NODE_MESH) + _k._s(name) + struct.pack("<i?", 0, True))
    b += struct.pack("<???", False, visible, False)
    b += struct.pack("<i", len(m.verts))
    rec = np.zeros((len(m.verts), 11), "<f4")
    rec[:, 0:3] = m.verts
    rec[:, 3:6] = m.normals
    rec[:, 8] = 1.0  # tangent x
    b += rec.tobytes()
    idx = m.tris.reshape(-1).astype("<u2")
    b += struct.pack("<i", len(idx)) + idx.tobytes()
    b += struct.pack("<IIff", 0, 0, 0.0, 0.0)
    lo, hi = m.verts.min(0), m.verts.max(0)
    centre = (lo + hi) / 2
    b += struct.pack("<3ff", *centre.tolist(), float(np.linalg.norm(hi - centre)))
    b += struct.pack("<?", visible)
    return bytes(b)


def _chunks(va: np.ndarray, t: np.ndarray, shared: bool = False, crease_deg: float = 30.0,
            apart: np.ndarray | None = None):
    """Split into pieces of at most MAX_VERTS vertices, grouped by 250 m cells so each piece is compact. apart: a
    number per triangle; those with different numbers never share a piece (layers.separate)."""
    m = _with_normals(va, t, shared, crease_deg)
    if apart is None or not apart.any():
        yield from _pieces(m, shared)
        return
    for number in range(int(apart.max()) + 1):
        tris = m.tris[apart == number]
        if len(tris):
            yield from _pieces(BulkMesh(m.verts, m.normals, tris), shared)


def _pieces(m: BulkMesh, shared: bool):
    cen = m.verts[m.tris].mean(1)
    order = np.lexsort((np.floor(cen[:, 2] / 250), np.floor(cen[:, 0] / 250)))
    tris = m.tris[order]
    if not shared:
        per = _k.MAX_VERTS // 3
        for s in range(0, len(tris), per):
            part = tris[s:s + per]
            used, local = np.unique(part, return_inverse=True)
            yield BulkMesh(m.verts[used], m.normals[used], local.reshape(-1, 3).astype(np.uint32))
        return
    # shared corners: as many triangles per piece as fit in MAX_VERTS vertices (neighbours share them)
    s, size = 0, _k.MAX_VERTS * 2
    while s < len(tris):
        part = tris[s:s + size]
        used, local = np.unique(part, return_inverse=True)
        if len(used) > _k.MAX_VERTS:
            size = max(_k.MAX_VERTS // 3, size // 2)
            continue
        yield BulkMesh(m.verts[used], m.normals[used], local.reshape(-1, 3).astype(np.uint32))
        s += len(part)
        size = min(size * 2, _k.MAX_VERTS * 2)


def write_kn5(path: Path, meshes: dict[str, np.ndarray], dummies: dict[str, list[float]], visible: bool = False,
              double_sided: bool = False, flip_walls: bool = False, shared_corners: bool = False,
              crease_deg: float = 30.0, apart: dict[str, np.ndarray] | None = None) -> None:
    """apart: per surface, which of its triangles mustn't share a mesh (layers.separate)."""
    apart = dict(apart or {})
    va = meshes.get("__verts__")
    if va is None:  # direct use with BulkMesh-free dicts (tests): nothing but dummies
        va = np.zeros((0, 3), np.float32)
    groups = {}
    for key, t in meshes.items():
        if key == "__verts__":
            continue
        if key in _k.WALL_KEYS:
            if flip_walls:
                t = t[:, [0, 2, 1]]
        elif double_sided:
            t = np.concatenate([t, t[:, [0, 2, 1]]])
            if key in apart:
                apart[key] = np.tile(apart[key], 2)
        groups[key] = t
    nodes = []
    for key, t in groups.items():
        # walls keep each triangle's own facing: AC's wall collisions use the corner normals, and averaged ones on
        # rocky slopes let the car slip through
        for i, piece in enumerate(_chunks(va, t, shared_corners and key not in _k.WALL_KEYS, crease_deg,
                                          apart.get(key))):
            nodes.append(_mesh_node(f"1{key}_{i}", piece, visible))
    with open(path, "wb") as fh:
        fh.write(b"sc6969" + struct.pack("<iii", _k.KN5_VERSION, 0, 1) + _k._material("physics"))
        fh.write(_k._base_node(Path(path).stem, _k.IDENTITY, len(nodes) + len(dummies)))
        for n in nodes:
            fh.write(n)
        for name, mtx in dummies.items():
            fh.write(_k._base_node(name, mtx, 0))


# ---------- size reduction ----------

# Los Santos + Blaine County, without North Yankton (prologue) and far-away DLC sets. GTA x0, y0, x1, y1.
GTA_MAP_BOUNDS = (-4200.0, -4200.0, 4700.0, 8300.0)


def in_bounds(s: Soup, bounds, zmin: float, zmax: float) -> np.ndarray:
    """Triangles whose centre is inside the map rectangle and between zmin and zmax (drops seabed and sky sets)."""
    c = s.verts[s.tris].mean(1)
    x0, y0, x1, y1 = bounds
    return (c[:, 0] >= x0) & (c[:, 0] <= x1) & (c[:, 1] >= y0) & (c[:, 1] <= y1) & (c[:, 2] >= zmin) & (c[:, 2] <= zmax)


def dedupe(s: Soup, prefer_up: bool = True) -> tuple[Soup, int]:
    """Drop triangles that use exactly the same three (welded) corners as another, in any order or winding: DLC
    replacement blocks often duplicate the original block's collision. Of a surface stored both ways round (thin
    double-sided ones: bridge decks) the copy facing up is kept - one facing down is an underside, a wall for the
    car's body (build_meshes), and the tyres would drop through the deck (round 21: -667, 2451)."""
    if not len(s.tris):
        return s, 0
    v = s.verts[s.tris].astype(np.float64)
    up = np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0])[:, 2] > 0
    order = np.argsort(~up, kind="stable") if prefer_up else np.arange(len(s.tris))  # upward first (else: before 2 Dec)
    key = np.sort(s.tris[order], axis=1)
    _, first = np.unique(key, axis=0, return_index=True)
    keep = np.zeros(len(s.tris), bool)
    keep[order[first]] = True
    return s.subset(keep), int((~keep).sum())


def _unit_normals(s: Soup, chunk: int = 2_000_000) -> np.ndarray:
    """(m, 3) float32 unit face normals (GTA space, from the winding), a chunk at a time (the map is big)."""
    out = np.zeros((len(s.tris), 3), np.float32)
    for i in range(0, len(s.tris), chunk):
        v = s.verts[s.tris[i:i + chunk]].astype(np.float64)
        n = np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0])
        ln = np.linalg.norm(n, axis=1)
        out[i:i + chunk] = n / np.where(ln > 0, ln, 1)[:, None]
    return out


def _edge_keys(t: np.ndarray, nverts: int) -> np.ndarray:
    """(3m,) int64 keys of the triangles' edges (each sorted), in the order edge 01, 12, 20 of every triangle."""
    a = np.concatenate([t[:, 0], t[:, 1], t[:, 2]]).astype(np.int64)
    b = np.concatenate([t[:, 1], t[:, 2], t[:, 0]]).astype(np.int64)
    return np.minimum(a, b) * nverts + np.maximum(a, b)


INVERTED_COPLANAR_DEG = 25.0


INVERTED_CLEAR_ABOVE = 1.5  # m: a face-down piece with something solid this close above it is a real underside


def _something_above(s: Soup, pts: np.ndarray, height: float, reach: float = 12.0) -> np.ndarray:
    """(k,) bool: some flat-ish face lies over each point (GTA x, y, z), 5 cm to `height` above it. Faces whose middle
    is more than `reach` away sideways aren't looked at (huge ones may be missed)."""
    from scipy.spatial import cKDTree
    out = np.zeros(len(pts), bool)
    if not len(pts) or not len(s.tris):
        return out
    cell = 8.0
    near_cells = {(int(x // cell) + dx, int(y // cell) + dy) for x, y, _ in pts for dx in (-2, -1, 0, 1, 2)
                  for dy in (-2, -1, 0, 1, 2)}
    want = np.array([a * 1_000_003 + b for a, b in near_cells], np.int64)
    cand, cxy = [], []
    for i in range(0, len(s.tris), 2_000_000):  # a chunk at a time: the whole map's middles would take a gigabyte
        c = s.verts[s.tris[i:i + 2_000_000]].mean(1)
        keys = np.floor(c[:, 0] / cell).astype(np.int64) * 1_000_003 + np.floor(c[:, 1] / cell).astype(np.int64)
        m = np.isin(keys, want)
        cand.append(np.nonzero(m)[0] + i)
        cxy.append(c[m, :2])
    cand = np.concatenate(cand)
    if not len(cand):
        return out
    tree = cKDTree(np.concatenate(cxy).astype(np.float64))
    for k, (x, y, z) in enumerate(pts):
        idx = cand[tree.query_ball_point([x, y], reach)]
        if not len(idx):
            continue
        v = s.verts[s.tris[idx]].astype(np.float64)
        (x1, y1, z1), (x2, y2, z2), (x3, y3, z3) = (v[:, m].T for m in range(3))
        d = (y2 - y3) * (x1 - x3) + (x3 - x2) * (y1 - y3)
        ok = np.abs(d) > 1e-9
        d = np.where(ok, d, 1)
        l1 = ((y2 - y3) * (x - x3) + (x3 - x2) * (y - y3)) / d
        l2 = ((y3 - y1) * (x - x3) + (x1 - x3) * (y - y3)) / d
        l3 = 1 - l1 - l2
        zz = l1 * z1 + l2 * z2 + l3 * z3
        out[k] = bool((ok & (l1 >= 0) & (l2 >= 0) & (l3 >= 0) & (zz > z + 0.05) & (zz <= z + height)).any())
    return out


def flip_inverted_roads(s: Soup) -> tuple[Soup, int]:
    """Turn up the flat pieces GTA stores facing down that are really part of a surface facing up (round 21,
    -797, 2117: joints across a bridge deck; GTA's collision works both ways round, build_meshes makes a face
    pointing down an underside - a WALL - and the tyres dropped through them onto a layer 16 cm below). A piece is
    turned when it carries on a flat face-up surface across an edge they share (on the far side of it, at about the
    same tilt once turned) with nothing solid just above it, and with it every flat face-down piece joined to it
    along an edge at about the same tilt. Real undersides stay: a slab's folds back under its top, a tunnel's
    ceiling has the roof right above it (review 2 Dec)."""
    if not len(s.tris):
        return s, 0
    cos_wall = math.cos(math.radians(WALL_SLOPE_DEG))
    cos_flat = math.cos(math.radians(INVERTED_COPLANAR_DEG))
    n = _unit_normals(s)
    up, down = n[:, 2] > cos_wall, n[:, 2] < -cos_wall
    if not down.any():
        return s, 0
    nv = len(s.verts)
    d = np.nonzero(down)[0]
    on_down = np.zeros(nv, bool)
    on_down[s.tris[d].ravel()] = True
    u = np.nonzero(up & (on_down[s.tris].sum(1) >= 2))[0]  # face-up faces touching face-down ones
    if not len(u):
        return s, 0

    def edges(faces):  # keys, face, the corner opposite each edge
        t = s.tris[faces].astype(np.int64)
        return (_edge_keys(t, nv), np.tile(faces, 3),
                np.concatenate([t[:, 2], t[:, 0], t[:, 1]]), np.concatenate([t[:, 0], t[:, 1], t[:, 2]]),
                np.concatenate([t[:, 1], t[:, 2], t[:, 0]]))

    ku, fu, ou, _, _ = edges(u)
    kd, fd, od, ad, bd = edges(d)
    order = np.argsort(ku)
    ku, fu, ou = ku[order], fu[order], ou[order]
    at = np.searchsorted(ku, kd)
    hit = at < len(ku)
    hit[hit] = ku[at[hit]] == kd[hit]
    if not hit.any():
        return s, 0
    e = np.nonzero(hit)[0]
    fdn, fup = fd[e], fu[at[e]]
    V = s.verts.astype(np.float64)
    p, q = V[ad[e]], V[bd[e]]
    side = lambda o: (q[:, 0] - p[:, 0]) * (V[o, 1] - p[:, 1]) - (q[:, 1] - p[:, 1]) * (V[o, 0] - p[:, 0])
    across = side(od[e]) * side(ou[at[e]]) < 0          # on the far side of the edge: it carries the surface on
    flat = (n[fup] * -n[fdn]).sum(1) > cos_flat          # at about the same tilt once turned
    cand = np.unique(fdn[across & flat])
    if not len(cand):
        return s, 0
    # down pieces joined along an edge, at about the same tilt: one piece, turned together
    order = np.argsort(kd, kind="stable")
    ks, fs = kd[order], np.tile(np.arange(len(d)), 3)[order]
    same = np.nonzero(ks[1:] == ks[:-1])[0]
    fa, fb = fs[same], fs[same + 1]
    ok = (n[d[fa]] * n[d[fb]]).sum(1) > cos_flat
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    g = coo_matrix((np.ones(int(ok.sum())), (fa[ok], fb[ok])), shape=(len(d), len(d)))
    _, comp = connected_components(g, directed=False)
    # each piece with a seed: is anything solid just above it? A few of its seeds tell (a ceiling has its roof all
    # over it); asking for every face took long on big pieces
    pos = np.full(len(s.tris), -1, np.int64)
    pos[d] = np.arange(len(d))
    cc = comp[pos[cand]]
    order2 = np.argsort(cc, kind="stable")
    cand, cc = cand[order2], cc[order2]
    starts = np.r_[0, np.nonzero(np.diff(cc))[0] + 1]
    ends = np.r_[starts[1:], len(cc)]
    pick = np.unique(np.concatenate([starts, (starts + ends - 1) // 2, ends - 1]))
    above = _something_above(s, V[s.tris[cand[pick]]].mean(1), INVERTED_CLEAR_ABOVE)
    blocked = np.unique(cc[pick][above])
    good = np.setdiff1d(np.unique(cc), blocked)
    turn = np.isin(comp, good)
    tris = s.tris.copy()
    idx = d[turn]
    tris[idx] = tris[idx][:, [0, 2, 1]]
    return Soup(s.verts, tris, s.mat, s.file, s.names, s.files), int(turn.sum())


ROAD_KEYS = ("ROAD", "KERB")


def bridge_cracks(s: Soup, keys: np.ndarray, max_gap: float = 0.6, max_dz: float = 0.1) -> tuple[Soup, np.ndarray, int]:
    """Close cracks between two road pieces at the same height (round 21, -667, 2451: a gap across a bridge deck
    went 11.6 m down; GTA's round wheels roll over it, AC's tyre looks straight down from one point and drops in).
    Two open road edges facing each other, with both ends at most max_gap apart and max_dz in height, get a road
    quad between them. Returns (soup, keys, quads added).
    Edges across a crack have their middles within max_gap too, so the edges are paired by their middles, a 100 m
    strip of the map and a million pairs at a time (2 Dec, the full map: pairing their corners instead made 916
    million combinations around the kerbs and ran out of memory)."""
    if max_gap <= 0 or not len(s.tris):
        return s, keys, 0
    from scipy.spatial import cKDTree
    cos_wall = math.cos(math.radians(WALL_SLOPE_DEG))
    n = _unit_normals(s)
    road = np.isin(keys, [KEYS.index(k) for k in ROAD_KEYS]) & (np.abs(n[:, 2]) > cos_wall)
    del n
    r = np.nonzero(road)[0]
    if not len(r):
        return s, keys, 0
    t = s.tris[r].astype(np.int64)
    ek = _edge_keys(t, len(s.verts))
    _, inv, cnt = np.unique(ek, return_inverse=True, return_counts=True)
    open_ = cnt[inv.reshape(-1)] == 1  # an edge only one road face has: the road ends there (or a crack starts)
    del inv, cnt, ek
    a = np.concatenate([t[:, 0], t[:, 1], t[:, 2]])[open_]
    b = np.concatenate([t[:, 1], t[:, 2], t[:, 0]])[open_]
    opp = np.concatenate([t[:, 2], t[:, 0], t[:, 1]])[open_]
    fk = np.tile(r, 3)[open_]
    del t
    if not len(a):
        return s, keys, 0
    V = s.verts.astype(np.float64)
    zs = max_gap / max_dz  # heights count this much more: 10 cm up is as far as 60 cm along
    mid = (V[a] + V[b]) / 2

    def outward(x, y, o):  # the side of edge x-y away from its face (flat), not normalised
        dx, dy = V[y, 0] - V[x, 0], V[y, 1] - V[x, 1]
        nx, ny = -dy, dx
        flip = nx * (V[o, 0] - V[x, 0]) + ny * (V[o, 1] - V[x, 1]) > 0
        return np.where(flip, -nx, nx), np.where(flip, -ny, ny)

    def near(p, q):  # points within max_gap along and max_dz up
        return (np.hypot(V[p, 0] - V[q, 0], V[p, 1] - V[q, 1]) <= max_gap) & (np.abs(V[p, 2] - V[q, 2]) <= max_dz)

    def facing_pairs(e, f, x_lo, x_hi):  # of edge pairs (e, f): the cracks, as (e, corner across a[e], across b[e])
        first = np.minimum(mid[e, 0], mid[f, 0])
        keep = (first >= x_lo) & (first < x_hi)  # each pair in one strip only
        keep &= ~((a[e] == a[f]) | (a[e] == b[f]) | (b[e] == a[f]) | (b[e] == b[f]))
        e, f = e[keep], f[keep]
        straight = near(a[e], a[f]) & near(b[e], b[f])
        ok = straight | (near(a[e], b[f]) & near(b[e], a[f]))
        e, f, straight = e[ok], f[ok], straight[ok]
        qa, qb = np.where(straight, a[f], b[f]), np.where(straight, b[f], a[f])
        nx, ny = outward(a[e], b[e], opp[e])
        mx = (V[qa, 0] + V[qb, 0] - V[a[e], 0] - V[b[e], 0]) / 2
        my = (V[qa, 1] + V[qb, 1] - V[a[e], 1] - V[b[e], 1]) / 2
        n2x, n2y = outward(a[f], b[f], opp[f])
        facing = (nx * mx + ny * my > 0) & (n2x * -mx + n2y * -my > 0)
        return e[facing], qa[facing], qb[facing]

    found_e, found_qa, found_qb = [], [], []
    strip = 100.0
    order = np.argsort(mid[:, 0], kind="stable")
    xs = mid[order, 0]
    x0 = float(np.floor(xs[0] / strip) * strip)
    while x0 <= xs[-1]:
        lo, hi = np.searchsorted(xs, x0 - max_gap), np.searchsorted(xs, x0 + strip + max_gap)
        sel = order[lo:hi]
        if len(sel) >= 2:
            m = mid[sel]
            pairs = cKDTree(np.c_[m[:, 0], m[:, 1], m[:, 2] * zs]).query_pairs(max_gap, output_type="ndarray")
            for c0 in range(0, len(pairs), 1_000_000):
                ce, cq, cr = facing_pairs(sel[pairs[c0:c0 + 1_000_000, 0]], sel[pairs[c0:c0 + 1_000_000, 1]], x0,
                                          x0 + strip)
                found_e.append(ce); found_qa.append(cq); found_qb.append(cr)
            del pairs
        x0 += strip
    if not found_e or not sum(len(x) for x in found_e):
        return s, keys, 0
    e, qa, qb = np.concatenate(found_e), np.concatenate(found_qa), np.concatenate(found_qb)
    del found_e, found_qa, found_qb, mid, order, xs
    q = np.stack([a[e], b[e], qb, qa, fk[e]], 1)  # the quad's corners, and the road piece it continues
    del e, qa, qb
    new = np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]])
    from_face = np.concatenate([q[:, 4], q[:, 4]])  # its material and file
    nq = len(q)
    del q
    p0, p1, p2 = new[:, 0], new[:, 1], new[:, 2]  # which way each faces (no copy of all their corners)
    nz = (V[p1, 0] - V[p0, 0]) * (V[p2, 1] - V[p0, 1]) - (V[p1, 1] - V[p0, 1]) * (V[p2, 0] - V[p0, 0])
    keep = np.abs(nz) > 1e-6
    new, nz, from_face = new[keep], nz[keep], from_face[keep]
    new[nz < 0] = new[nz < 0][:, [0, 2, 1]]  # facing up
    out = Soup(s.verts, np.concatenate([s.tris, new.astype(np.uint32)]), np.concatenate([s.mat, s.mat[from_face]]),
               np.concatenate([s.file, s.file[from_face]]), s.names, s.files)
    return out, np.concatenate([keys, keys[from_face]]), nq


def busiest_cells(s: Soup, cell: float = 2000.0, top: int = 8) -> list[tuple[int, int, int]]:
    """(cell x, cell y, triangles) of the densest cell x cell areas, to see where the triangles are."""
    c = s.verts[s.tris].mean(1)
    cx = np.floor(c[:, 0] / cell).astype(np.int64)
    cy = np.floor(c[:, 1] / cell).astype(np.int64)
    u, n = np.unique(np.stack([cx, cy], 1), axis=0, return_counts=True)
    order = np.argsort(-n)[:top]
    return [(int(u[i, 0] * cell), int(u[i, 1] * cell), int(n[i])) for i in order]


# ---------- interiors ----------

def _rotate(q, v: np.ndarray) -> np.ndarray:
    x, y, z, w = q
    u = np.array([x, y, z], np.float64)
    t = 2.0 * np.cross(u, v)
    return v + w * t + np.cross(u, t)


def place_interiors(s: Soup, instances) -> tuple[Soup, int, list[str]]:
    """Add a placed copy of each interior's collision (file named like the interior) at its map position and
    rotation. Copies are named '<interior>@<n>'; the local-coordinate originals stay (the interior filter drops
    them). Returns (soup, copies placed, interior names with no collision file)."""
    by_name = {f.lower().removesuffix(".xml").removesuffix(".ybn"): i for i, f in enumerate(s.files)}
    verts, tris, mats, files = [s.verts], [s.tris], [s.mat], [s.file]
    names = list(s.files)
    nverts = len(s.verts)
    seen: dict[str, int] = {}
    missing: list[str] = []
    placed = 0
    for name, pos, rot in instances:
        fid = by_name.get(name)
        if fid is None:
            if name not in missing:
                missing.append(name)
            continue
        sel = s.file == fid
        if not sel.any():
            continue
        t = s.tris[sel]
        used, local = np.unique(t, return_inverse=True)
        v = _rotate(rot, s.verts[used].astype(np.float64)) + np.asarray(pos, np.float64)
        seen[name] = seen.get(name, 0) + 1
        names.append(f"{name}@{seen[name]}")
        verts.append(v.astype(np.float32))
        tris.append((local.reshape(-1, 3) + nverts).astype(np.uint32))
        mats.append(s.mat[sel])
        files.append(np.full(len(t), len(names) - 1, np.uint32))
        nverts += len(used)
        placed += 1
    out = Soup(np.concatenate(verts), np.concatenate(tris), np.concatenate(mats), np.concatenate(files), s.names, names)
    return out, placed, missing


# ---------- kerb ramps ----------

def ramp_kerbs(s: Soup, keys: np.ndarray, step_height: float, ratio: float) -> tuple[Soup, np.ndarray, int]:
    """For every low steep drivable face (kerb sides, steps), add a sloped copy whose bottom edge sits `ratio` x
    the face height out in front of it, so AC's tyres roll up a short ramp instead of hitting a vertical step."""
    if ratio <= 0 or not len(s.tris):
        return s, keys, 0
    v = s.verts[s.tris].astype(np.float64)
    n = np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0])
    length = np.linalg.norm(n, axis=1)
    steep = np.abs(n[:, 2]) < (math.cos(math.radians(WALL_SLOPE_DEG)) - 1e-9) * np.maximum(length, 1e-12)
    zmin, zmax = v[:, :, 2].min(1), v[:, :, 2].max(1)
    height = zmax - zmin
    roadlike = (keys == KEYS.index("ROAD")) | (keys == KEYS.index("KERB"))  # kerbs and steps, not rocks or terrain
    pick = steep & (length > 0) & (height > 0.02) & (height < step_height) & roadlike
    if not pick.any():
        return s, keys, 0
    vp, nh, hp = v[pick], n[pick, :2], height[pick]
    nh = nh / np.maximum(np.linalg.norm(nh, axis=1, keepdims=True), 1e-12)
    bottom = vp[:, :, 2] < (zmin[pick][:, None] + 0.01)  # corners on the bottom edge move out
    shift = np.zeros_like(vp)
    shift[:, :, :2] = (nh * (ratio * hp)[:, None])[:, None, :] * bottom[:, :, None]
    new_v = (vp + shift).reshape(-1, 3).astype(np.float32)
    base = len(s.verts)
    new_t = (np.arange(len(new_v), dtype=np.uint32) + base).reshape(-1, 3)
    out = Soup(np.concatenate([s.verts, new_v]), np.concatenate([s.tris, new_t]), np.concatenate([s.mat, s.mat[pick]]),
               np.concatenate([s.file, s.file[pick]]), s.names, s.files)
    return out, np.concatenate([keys, keys[pick]]), int(pick.sum())


# ---------- simplify (smaller track, less memory in AC) ----------

TERRAIN_KEYS = ("GRASS", "SAND", "GRAVEL", "SNOW", "ICE")


OFFROAD_KEYS = ("GRAVEL", "GRASS", "SAND", "SNOW")


def smooth_offroad(s: Soup, keys: np.ndarray, max_move: float, passes: int = 4,
                   chunk: int = 4_000_000) -> tuple[Soup, int]:
    """Round off the sharpest small edges of off-road ground: each corner used only by off-road triangles moves up
    or down half way towards the plane that best fits its neighbours (so an even slope stays exactly as it is and
    only bumps on it are rounded), at most max_move metres from where GTA has it (the GTA car follows AC's, so a few
    centimetres don't show), never sideways. Corners shared with roads, kerbs or walls, and corners on an open mesh
    edge (a seam the weld couldn't join, a T-junction with a road), stay exactly as GTA's: no steps, no cracks.
    Works through the triangles in chunks (the whole map has tens of millions). Returns the new soup and how many
    corners moved."""
    if max_move <= 0 or len(s.tris) == 0:
        return s, 0
    off = np.isin(keys, [KEYS.index(k) for k in OFFROAD_KEYS])
    if not off.any():
        return s, 0
    used, inv = np.unique(s.tris[off], return_inverse=True)  # the off-road corners, numbered 0..n-1
    t = inv.reshape(-1, 3).astype(np.int32)
    del inv
    nv = len(used)
    free = np.ones(nv, bool)
    other = np.zeros(len(s.verts), bool)
    other[s.tris[~off].ravel()] = True
    free &= ~other[used]
    del other
    x = s.verts[used, 0].astype(np.float64)
    y = s.verts[used, 1].astype(np.float64)
    z0 = s.verts[used, 2].astype(np.float64)

    def edges():  # every triangle's three directed edges a -> b, a chunk at a time
        for c in range(0, len(t), chunk):
            part = t[c:c + chunk]
            for k in range(3):
                yield part[:, k], part[:, (k + 1) % 3]

    # each neighbour's offset, summed per corner (for the plane fit); an inside corner of a consistently wound mesh
    # has every neighbour once as an edge out and once as an edge in, an edge corner doesn't (hashed sums differ)
    h = np.random.default_rng(0).random(nv)
    n, sx, sy, sxx, sxy, syy, hdiff = (np.zeros(nv) for _ in range(7))
    for a, b in edges():
        dx, dy = x[b] - x[a], y[b] - y[a]
        n += np.bincount(a, minlength=nv)
        sx += np.bincount(a, dx, nv)
        sy += np.bincount(a, dy, nv)
        sxx += np.bincount(a, dx * dx, nv)
        sxy += np.bincount(a, dx * dy, nv)
        syy += np.bincount(a, dy * dy, nv)
        hdiff += np.bincount(a, h[b], nv) - np.bincount(b, h[a], nv)
    free &= (np.abs(hdiff) < 1e-9) & (n >= 3)
    del hdiff, h
    det = sxx * (syy * n - sy * sy) - sxy * (sxy * n - sy * sx) + sx * (sxy * sy - syy * sx)
    ok = np.abs(det) > 1e-9
    z = z0.copy()
    for _ in range(passes):
        sz, sxz, syz = np.zeros(nv), np.zeros(nv), np.zeros(nv)
        for a, b in edges():
            dz = z[b]
            sz += np.bincount(a, dz, nv)
            sxz += np.bincount(a, (x[b] - x[a]) * dz, nv)
            syz += np.bincount(a, (y[b] - y[a]) * dz, nv)
        # the fitted plane's height at the corner itself (Cramer's rule on the 3x3 normal equations)
        dc = sxx * (syy * sz - syz * sy) - sxy * (sxy * sz - syz * sx) + sxz * (sxy * sy - syy * sx)
        plane = np.where(ok, dc / np.where(ok, det, 1), sz / np.maximum(n, 1))
        z = np.where(free, z + 0.5 * (plane - z), z)
        z = np.clip(z, z0 - max_move, z0 + max_move)
    verts = s.verts.copy()
    verts[used, 2] = z.astype(np.float32)
    return replace(s, verts=verts), int(np.count_nonzero(np.abs(z - z0) > 1e-4))


def simplify(s: Soup, keys: np.ndarray, terrain_cell=(3.0, 0.3), wall_cell=0.75) -> tuple[Soup, np.ndarray, int]:
    """Fewer triangles where detail doesn't matter: corners of terrain (grass, sand, gravel...) that lie within one
    cell of each other (terrain_cell = (across, height) metres) are merged into their average, likewise wall corners
    (wall_cell metres every way); triangles that collapse are dropped. Corners shared with roads, kerbs or another
    kind of surface never move, so roads stay exactly as they are and no gaps open at their edges.
    Returns (soup, keys, triangles removed)."""
    if not len(s.tris):
        return s, keys, 0
    group = np.full(len(KEYS), -1, np.int64)  # surface key -> simplify group (-1 = keep exactly)
    for k in TERRAIN_KEYS:
        group[KEYS.index(k)] = 0
    group[WALL] = 1
    tg = group[keys]                                       # per triangle
    nv = len(s.verts)
    vg = np.full(nv, -2, np.int64)                         # per vertex: -2 unused, -1 keep, 0/1 group
    flat_v = s.tris.reshape(-1)
    flat_g = np.repeat(tg, 3)
    # a vertex is movable only if every triangle using it is in the same simplify group
    lo = np.full(nv, 99, np.int64)
    hi = np.full(nv, -99, np.int64)
    np.minimum.at(lo, flat_v, flat_g)
    np.maximum.at(hi, flat_v, flat_g)
    used = lo != 99
    vg[used] = np.where(lo[used] == hi[used], lo[used], -1)
    v = s.verts.astype(np.float64)
    cell = np.zeros((nv, 3))
    cell[vg == 0] = (terrain_cell[0], terrain_cell[0], terrain_cell[1])
    cell[vg == 1] = wall_cell
    movable = vg >= 0
    key = np.zeros((nv, 4), np.int64)
    key[:, 0] = vg
    key[movable, 1:] = np.floor(v[movable] / cell[movable]).astype(np.int64)
    key[~movable, 1:] = np.arange(nv)[~movable, None]  # fixed vertices: a cell of their own
    key[~movable, 0] = -1 - np.arange(nv)[~movable]
    _, rep, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
    inv = inv.reshape(-1)
    counts = np.bincount(inv, minlength=len(rep)).astype(np.float64)
    newv = np.zeros((len(rep), 3))
    for d in range(3):
        newv[:, d] = np.bincount(inv, weights=v[:, d], minlength=len(rep)) / counts
    tris = inv[s.tris]
    keep = (tris[:, 0] != tris[:, 1]) & (tris[:, 1] != tris[:, 2]) & (tris[:, 0] != tris[:, 2])
    # merged triangles that now lie on top of each other: keep one
    idx = np.nonzero(keep)[0]
    _, first = np.unique(np.sort(tris[idx], axis=1), axis=0, return_index=True)
    keep = np.zeros(len(tris), bool)
    keep[idx[first]] = True
    out = Soup(newv.astype(np.float32), tris[keep].astype(np.uint32), s.mat[keep], s.file[keep], s.names, s.files)
    return out, keys[keep], int(len(s.tris) - int(keep.sum()))


# ---------- .gtac (from tools/gtaextract) ----------

def load_gtac(path: Path) -> Soup:
    """World-space collision written by GtaExtract (format described in tools/gtaextract/GtacWriter.cs)."""
    with open(path, "rb") as f:
        head = f.read(28)
        if len(head) < 28 or head[:8] != b"GTACOL1\0":
            raise SystemExit(f"{path} is not a GtaExtract collision file")
        version, nv, nt, nn, nf = struct.unpack("<5I", head[8:])
        if version != 1:
            raise SystemExit(f"{path}: unsupported .gtac version {version}")
        verts = np.fromfile(f, "<f4", nv * 3).reshape(-1, 3)
        tris = np.fromfile(f, "<u4", nt * 3).reshape(-1, 3)
        mat = np.fromfile(f, "<u2", nt)
        fid = np.fromfile(f, "<u4", nt)

        def strings(n):
            out = []
            for _ in range(n):
                (ln,) = struct.unpack("<H", f.read(2))
                out.append(f.read(ln).decode("utf-8", "replace"))
            return out

        names, files = strings(nn), strings(nf)
    return Soup(verts.astype(np.float32), tris.astype(np.uint32), mat.astype(np.uint16), fid.astype(np.uint32),
                names, files)
