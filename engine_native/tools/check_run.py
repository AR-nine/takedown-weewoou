"""Check a complete native LAN auto-drive log, without launching Cemu."""
import re
import sys
from pathlib import Path


def require(ok, reason):
    if not ok:
        raise SystemExit(f"FAIL: {reason}")


def check(path):
    rows = [dict(re.findall(r"(\w+)=([^\s]+)", line))
            for line in path.read_text(encoding="utf8").splitlines()
            if "telemetry=" in line]

    def events(kind):
        return [row for row in rows if row["telemetry"] == kind]

    require(len(events("native_init")) == 1, "expected one boot")
    for name, core in (("native_audio", "0"), ("native_loop", "1"), ("physics", "2")):
        require(any(r.get("core") == core for r in events(name)), f"{name} core")
    require(events("native_loop")[0]["pilot"] == "1" and not events("manual"), "auto-drive")
    a = events("native_assets")[0]
    require(all(int(a[k]) > 0 for k in ("crash1_rws", "bgd", "sectors", "samples", "hit")),
            "missing headers, scenery or effect sample")
    require(len(a["car_indices"].split(",")) == 2 and
            all(int(n) > 0 for n in a["car_indices"].split(",")), "vehicle data")
    require(any(r.get("first_texture") == "1" for r in events("native_video")) and
            not any("fallback" in r for r in events("native_video")), "intro decode")
    require(any(r.get("ax") == r.get("pcm") == "1" for r in events("native_audio")), "audio")
    states = events("native_state")
    modes = [int(r["mode"]) for r in states]
    require(modes[:5] == [1, 2, 3, 4, 5] and modes[-1:] == [7] and 4 in modes[5:],
            "need menu, garage, route, race, impact, return to race and results")
    require(int(states[-1]["crashes"]) > 0, "no impacts")
    views = events("native_view")
    for mode in ("4", "5"):
        for view, size in enumerate(("1280x720", "854x480")):
            require(any(r["mode"] == mode and r["view"] == str(view) and
                        r["size"] == size for r in views), f"target {size} in mode {mode}")
    if any(r["ok"] != "1" for r in views):
        print("WARNING: pixel probe failed. Check both windows visually.")
    profiles = events("native_profile")
    require(all(int(r["underruns"]) == 0 for r in profiles), "AX underrun")
    totals = {int(r["mode"]): r for r in profiles}
    for mode, name in enumerate(("intro", "menu", "garage", "route", "race", "impact")):
        require(mode in totals, f"no timing for {name}")
        frames, us = int(totals[mode]["frames"]), int(totals[mode]["us"])
        require(frames > 0 and us > 0, f"empty timing for {name}")
        print(f"{name}: {frames} frames, {frames*1e6/us:.2f} FPS, {us/frames/1000:.3f} ms")
    require(int(profiles[-1]["ax_nonzero"]) > int(totals[3]["ax_nonzero"]), "silent race")
    print(f"Telemetry passed. Impacts {states[-1]['crashes']}, sectors {a['sectors']}")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python check_run.py takedown-native.log")
    check(Path(sys.argv[1]))
