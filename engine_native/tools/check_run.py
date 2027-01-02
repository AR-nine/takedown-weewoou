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
    require(events("native_assets"), "asset report")
    require(events("native_map"), "missing original road")
    require(events("native_vdb") and events("native_surface"), "vehicle or route database")
    vdb = events("native_vdb")[0]
    surface = events("native_surface")[0]
    require(int(vdb["tuned"]) == 67 and int(vdb["hulls"]) == 107 and
            int(vdb["traffic"]) > 0 and int(surface["stations"]) == 1013 and
            int(surface["links"]) > 0, "missing contact geometry")
    require(any(int(row["weights"]) and int(row["impulse"]) > 0
                for row in events("native_contact")), "missing weighted impact")
    scene = events("native_map")[0]
    require(scene["route"] == "1" and int(scene["materials"]) > 100 and
            int(scene["playable"]) == 67 and int(scene["traffic"]) == 40 and
            int(scene["sky"]) and int(scene["env"]), "incomplete C3 native scene")
    require(not events("native_stall") and
            all(r.get("recovered") == "1" for r in events("gx2_fence")) and
            all(r["rc"] == "0" for r in events("native_exit")), "GPU fence or exit")
    require(not events("gx2_fence_wait"), "unexpected timestamp wait")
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
    require(events("native_scan"), "missing output mode")
    tv = {"7": "1920x1080", "4": "1280x720"}[events("native_scan")[0]["target"]]
    require(any(r["view"]=="0" and r["mode"]=="1" and r["size"]==tv for r in views),
            "menu target")
    tv = "1280x720"
    for mode in ("4", "5"):
        for view, size in enumerate((tv, "854x480")):
            require(any(r["mode"] == mode and r["view"] == str(view) and
                        r["size"] == size for r in views), f"target {size} in mode {mode}")
    if any(r["ok"] != "1" for r in views):
        print("WARNING: pixel probe failed. Check both windows visually.")
    rear = events("native_rear")
    require(rear and max(int(r["tv"]) for r in rear) >= 5000 and
            all(int(r["tv"]) == 2 * int(r["drc"]) for r in rear),
            "expected one rear draw per two solo TV frames")
    if events("native_inputs"):
        samples = events("native_vehicle")
        require(any(r.get("wheel_hits") == "4" for r in samples), "no four-wheel mesh sample")
        require(any(int(r["boost"]) for r in samples), "missing boost")
        require(any(int(r["slip_milli"]) > 0 for r in samples), "missing slip")
    # Each LAN preview precedes the candidate mask for that crash. The
    # contacted car can differ from a candidate from earlier in the race.
    pending = 0
    masks = []
    for row in rows:
        if row["telemetry"] == "native_attack_preview":
            slot, kind = int(row["slot"]), int(row["type"])
            require(0 <= slot < 5 and 0 <= kind < 4, "invalid candidate or type")
            require(not pending & (1 << slot), "duplicate preview")
            pending |= 1 << slot
            require(int(row["normal_bp"]) == (50, 20, 30, 15)[kind] and
                    int(row["super_bp"]) == (80, 30, 30, 30)[kind], "unexpected C3 score table")
        elif row["telemetry"] == "native_candidates":
            require(pending == int(row["mask"]), "missing or unpaired preview")
            require(not pending & (1 << int(row["source"])), "self candidate")
            masks.append(pending)
            pending = 0
    require(not pending and len(masks) == int(states[-1]["crashes"]), "incomplete candidate trace")
    print(f"Crashes with candidates: {sum(bool(m) for m in masks)} of {len(masks)}")
    probes = events("native_probes")
    require(probes and int(events("native_surface")[0].get("road_bytes",0)) > 0,
            "no cached four-wheel timing")
    timings = [int(r["total_us"])/int(r["batches"]) for r in probes]
    print(f"Four wheel probes: {sum(timings)/len(timings):.3f} us mean, "
          f"{max(timings):.3f} us worst batch mean over {len(timings)} batches")
    require(max(timings)<200, "mean four-wheel contact budget exceeded")
    profiles = events("native_profile")
    require(all(int(r["underruns"]) == 0 for r in profiles), "AX underrun")
    totals = {int(r["mode"]): r for r in profiles}
    for mode, name in enumerate(("intro", "menu", "garage", "route", "race", "impact")):
        require(mode in totals, f"no timing for {name}")
        frames, us = int(totals[mode]["frames"]), int(totals[mode]["us"])
        require(frames > 0 and us > 0, f"empty timing for {name}")
        print(f"{name}: {frames} frames, {frames*1e6/us:.2f} FPS, {us/frames/1000:.3f} ms")
    require(sum(int(totals[m]["frames"]) for m in (4, 5)) >= 5000, "short run")
    require(int(profiles[-1]["ax_nonzero"]) > int(totals[3]["ax_nonzero"]), "silent race")
    print(f"Telemetry passed. Impacts {states[-1]['crashes']}, sectors {a['sectors']}")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python check_run.py takedown-native.log")
    check(Path(sys.argv[1]))
