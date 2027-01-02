"""Summarize a single local run. UDP samples may be missing or out of order."""
import argparse
from collections import Counter
from pathlib import Path
import re


def report(path, show_sites=False, require_pair=False):
    sites = {}
    routes = []
    packets = {}
    split = {}
    arena = []
    times, frames = Counter(), Counter()
    pads, attached, reports = set(), set(), set()
    last = {}
    samples = {}
    race_start = None
    beats = []
    window = Counter()
    weight = 0
    progress = None
    for line in path.open(encoding="utf-8", errors="replace"):
        if "telemetry=" not in line:
            continue
        d = dict(re.findall(r"(\w+)=(\S+)", line))
        event = d.get("telemetry")
        if event == "xid_sources":
            pads.add((d.get("vpad"), d.get("kpad_mask"), d.get("first_channel"), d.get("ext")))
        elif event == "xid_connected":
            attached.add(d.get("hc"))
        elif event == "xid_input":
            reports.add(d.get("hc"))
        elif event == "pb_site":
            sites[d["range"], d["first"]] = d["words"]
        elif event == "td_pilot" and d.get("phase") == "6":
            race_start = int(d["presented"])
            samples.clear()
            last.clear()
            beats.clear()
            window.clear()
            weight = 0
            progress = None
            routes.clear()
            packets.clear()
            split.clear()
            arena.clear()
            times.clear()
            frames.clear()
            print("Race window starts at frame", d.get("presented"))
        elif event == "heartbeat" and race_start is not None:
            if not d.get("presented", "").isdecimal() or not d.get("elapsed_ms", "").isdecimal():
                continue
            pos = int(d["presented"]) - race_start
            if 0 <= pos <= 1200:
                if beats and progress:
                    count = int(progress.get("profile_frames", "0"))
                    weight += count
                    for key, value in progress.items():
                        if key.endswith("_us") and value.isdecimal():
                            window[key] += count * int(value)
                beats.append((pos, int(d["elapsed_ms"])))
            progress = None
        elif event in ("gx2_resident", "gx2_topology", "nv2a_worker"):
            sample = {k: int(v) for k, v in d.items() if v.isdecimal()}
            first, _ = samples.get(event, (sample, sample))
            samples[event] = first, sample
            last[event] = line.strip()
        elif event == "gx2_arena":
            sample = (int(d["arena_draws"]), int(d["attrib_binds"]))
            if len(arena) == 2:
                arena.pop()
            arena.append(sample)
        elif event in ("gx2_runs", "gx2_spans"):
            table = packets if event == "gx2_runs" else split
            table[int(d["flips"])] = {k: int(v) for k, v in d.items() if v.isdecimal()}
        elif event == "pb_routes":
            sample = {k: int(v) for k, v in d.items() if v.isdecimal()}
            if routes and sample["flips"] <= routes[-1]["flips"]:
                raise ValueError("Expected one ordered run")
            routes.append(sample)
        elif event in ("gx2_cost", "runtime_progress"):
            if event == "runtime_progress":
                progress = d
            n = int(d.get("profile_frames", d.get("frames", "0")))
            for key, value in d.items():
                if key.endswith("_us") and value.isdecimal():
                    times[key] += int(value) * n
                    frames[key] += n
        elif event == "gx2_vehicle":
            last[event] = line.strip()
    print("Sources (VPAD, remote mask, first channel, extension)", sorted(pads, key=str))
    print("Attached HC", sorted(attached), "reporting HC", sorted(reports))
    print("First observed scalar and packet starts across the run", len(sites))
    if show_sites:
        for (bulk, addr), words in sorted(sites.items()):
            print("range/payload" if bulk == "1" else "scalar", addr, "first words", words)
    if len(routes) > 1:
        a, b = routes[0], routes[-1]
        print("Route deltas between flips", a["flips"], "and", b["flips"])
        for key in b:
            if key != "flips" and key in a:
                print(key, b[key] - a[key])
        # Use matching endpoints only. A split draw starting on one job
        # and finishing on the next is accounted for at submission.
        for name, table in (("complete", packets), ("split", split)):
            x, y = table.get(a["flips"]), table.get(b["flips"])
            if x and y:
                delta = {k: y[k] - v for k, v in x.items() if k != "flips" and k in y}
                if any(v < 0 for v in delta.values()):
                    raise ValueError("Non-monotonic " + name + " route counters")
                print(name, "route deltas", delta)
    if len(arena) == 2:
        draws, binds = (end - start for start, end in zip(*arena))
        if draws > 0:
            print("Arena draws", draws, "attribute bindings", binds, f"({100*binds/draws:.1f}%)")
    for key in ("guest", "nv2a", "nv2a_pb_parse", "nv2a_state", "vtx_unpack",
                "vtx_submit", "gx2", "gx2_target", "gx2_draw", "gx2_other",
                "tv_misc", "drc", "scan", "finish"):
        field = key + "_us"
        if frames[field]:
            print(key, round(times[field] / frames[field] / 1000, 2), "ms/frame")
    if len(beats) >= 2:
        span = beats[-1][0] - beats[0][0]
        elapsed = beats[-1][1] - beats[0][1]
        if span > 0 and elapsed > 0:
            print("Race heartbeat window", beats[0][0], beats[-1][0],
                  f"{1000 * span / elapsed:.2f} FPS")
            if weight:
                print("Profiled frames in heartbeat window", weight)
                for key in ("guest_us", "nv2a_us", "vtx_unpack_us", "vtx_submit_us", "gx2_us"):
                    if key in window:
                        print("window", key, round(window[key] / weight / 1000, 2), "ms/frame")
    # These are independent sample windows. Never count menu misses as
    # race work or divide a cumulative cache count by a single frame.
    for event, (first, end) in samples.items():
        keys = {"gx2_resident": ("early_hits", "hits", "fills"),
                "gx2_topology": ("hits", "misses"),
                "nv2a_worker": ("puts", "snapshots", "post_ack_us")}[event]
        delta = {k: end[k] - first[k] for k in keys if k in first and k in end}
        if any(delta.values()) and all(v >= 0 for v in delta.values()):
            print(event, "sample deltas", delta)
    for entry in last.values():
        print(entry)
    if require_pair and not {"0", "1"} <= attached & reports:
        raise SystemExit("Missing attachment or report for one of the two controllers")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--sites", action="store_true")
    parser.add_argument("--require-pair", action="store_true")
    args = parser.parse_args()
    report(args.log, args.sites, args.require_pair)
