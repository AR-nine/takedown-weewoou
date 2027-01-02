"""Summarize a single local run. UDP samples may be missing or out of order."""
import argparse
from collections import Counter
from pathlib import Path
import re


def report(path, show_sites=False, require_pair=False):
    sites = {}
    routes = []
    arena = []
    times, frames = Counter(), Counter()
    pads, attached, reports = set(), set(), set()
    last = {}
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
            routes.clear()
            arena.clear()
            times.clear()
            frames.clear()
            print("Race window starts at frame", d.get("presented"))
        elif event == "gx2_arena":
            sample = (int(d["arena_draws"]), int(d["attrib_binds"]))
            if len(arena) == 2:
                arena.pop()
            arena.append(sample)
        elif event == "pb_routes":
            sample = {k: int(v) for k, v in d.items() if v.isdecimal()}
            if routes and sample["flips"] <= routes[-1]["flips"]:
                raise ValueError("Expected one ordered run")
            routes.append(sample)
        elif event in ("gx2_cost", "runtime_progress"):
            n = int(d.get("profile_frames", d.get("frames", "0")))
            for key, value in d.items():
                if key.endswith("_us") and value.isdecimal():
                    times[key] += int(value) * n
                    frames[key] += n
        elif event in ("gx2_resident", "gx2_topology", "gx2_vehicle"):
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
