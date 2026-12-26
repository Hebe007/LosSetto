import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import linkpeek  # noqa: E402


def test_decode_matches_layout():
    assert linkpeek.SIZE == 412
    vals = [0x47544143, 1, 42, 3, 1, 2, 3, 0, 0, -1, 0, 1, 0, 5, 0, 0, 0, 0, 0, 9, 9, 9, 9, 12.5, 4200, 88, 1300, 4, 0.31, 450, 0.6, 0.1, 7, 1, 4, 30, 60, 7500, 0.5, 80, 81, 82, 83, 26, 26, 27, 27, 0, 0, 0.1, 0.1, 3, 12.5, b"ks_bmw_m1", 0.72, 0.72, 0.7, 0.7, 0x03030404, b"BMW M1", b"BMW", b"street,classic", 277, 1300, 1978]
    d = linkpeek.decode(struct.pack(linkpeek.FMT, *vals))
    assert d["magic_ok"] and d["seq"] == 42 and d["resets"] == 3
    assert d["pos"] == (1, 2, 3) and d["fwd"] == (0, 0, -1)
    assert d["rpm"] == 4200 and d["speed_kmh"] == 88 and d["mass"] == 1300 and d["gear"] == 4
    assert abs(d["ride_height"] - 0.31) < 1e-6
    assert d["car"] == "ks_bmw_m1"
    assert d["title"] == "BMW M1" and d["brand"] == "BMW" and d["tags"] == "street,classic" and d["year"] == 1978
    assert d["surface_types"] == (4, 4, 3, 3) and abs(d["surface_grip"][0] - 0.72) < 1e-6
    assert d["wheel_angle"] == 12.5 and d["tyres_blown"] == 4 and d["fuel"] == 30 and d["tyre_temp"] == (80, 81, 82, 83)


def test_raw_lines_show_every_slot():
    buf = struct.pack("<103I", *range(103))
    lines = linkpeek.raw_lines(buf)
    assert len(lines) == 103 and "slot  5  int            5" in lines[5]
