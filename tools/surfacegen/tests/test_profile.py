from surfacegen import profile, track


def test_rally_profile_makes_offroad_drivable_and_switching_needs_no_rebuild(tmp_path):
    data = tmp_path / "gta_ls" / "full" / "data"
    data.mkdir(parents=True)
    (data / "surfaces.ini").write_text(track.surfaces_ini({"ROAD", "GRASS", "GRAVEL", "SAND"}, "circuit"))
    assert "DAMPING=0.1" in (data / "surfaces.ini").read_text()
    profile.main(["--track", str(tmp_path / "gta_ls"), "--layout", "full", "--profile", "rally"])
    text = (data / "surfaces.ini").read_text()
    sections = {s.split("KEY=")[1].split("\n")[0]: s for s in text.split("\n\n") if "KEY=" in s}
    assert set(sections) == {"ROAD", "GRASS", "GRAVEL", "SAND"}
    assert "FRICTION=0.72" in sections["GRAVEL"] and "DAMPING=0\n" in sections["GRAVEL"] + "\n"
    assert "_EXT_SURFACE_TYPE=GRAVEL" in sections["GRAVEL"] and "_EXT_PERLIN_NOISE=1" in sections["GRAVEL"]
    assert "FRICTION=0.66\n" in sections["GRASS"] and "DAMPING=0.04" in sections["GRASS"]
    assert "FRICTION=0.68" in sections["SAND"] and "DAMPING=0.04" in sections["SAND"]
    assert "FRICTION=0.99" in sections["ROAD"]  # roads unchanged
    for name, gravel in (("rally_loose", "0.66"), ("rally_firm", "0.78")):
        profile.main(["--track", str(tmp_path / "gta_ls"), "--layout", "full", "--profile", name])
        assert f"FRICTION={gravel}\n" in (data / "surfaces.ini").read_text().split("KEY=GRAVEL")[1]
    profile.main(["--track", str(tmp_path / "gta_ls"), "--layout", "full", "--profile", "circuit"])
    assert "FRICTION=0.6" in (data / "surfaces.ini").read_text()


def test_offroad_never_draggy_or_too_bumpy():
    for name, table in track.PROFILES.items():
        if name == "circuit":
            continue
        for key in ("GRASS", "SAND", "GRAVEL", "SNOW"):
            assert table[key]["DAMPING"] <= 0.04, (name, key)
            assert table[key]["SIN_HEIGHT"] <= 0.01, (name, key)
