"""Validate local visible Cemu reports before publishing either package."""
import argparse
import csv
from pathlib import Path
import re

from check_geometry import check

MINIMUM = {
    "xr_runtime_subset": 1951, "xr_connected_subset": 802,
    "xr_xbe_contract": 533, "xr_cafe_core_contract": 855,
    "xr_nt_contract": 144, "xr_kernel_data_contract": 5066,
    "xr_import_contract": 298, "xr_vector_contract": 154,
    "xr_services_contract": 733, "xr_portable_codegen_contract": 20,
    "xr_adapter_contract": 821 + 3 * 64,
    "td_stop_contract": 19, "td_h264_contract": 68, "td_pcm_contract": 1246,
    "td_tutorial_contract": 134, "td_indexed_contract": 9312 + 8 + 7 + 2 * 8,
}


def native_geometry(path):
    """Require independent evidence in the race, beyond menu counters."""
    racing = False
    limits = {}
    for line in path.open(encoding="utf-8", errors="replace"):
        if line.startswith("telemetry=td_pilot phase=6 "):
            racing = True
            limits.clear()
        if not racing or not line.startswith(("telemetry=gx2_resident ", "telemetry=gx2_topology ",
                                               "telemetry=nv2a_worker ")):
            continue
        d = dict(re.findall(r"(\w+)=(\w+)", line))
        event = d["telemetry"]
        if event == "gx2_resident":
            value = int(d.get("early_hits", 0))
            if value > int(d["hits"]) or int(d["bytes"]) > 16 * 1024 * 1024:
                raise ValueError("invalid resident mesh counters")
        elif event == "gx2_topology":
            value = int(d["hits"])
        else:
            if d["core"] != "1" or d["slots"] != "3":
                raise ValueError("expected both slots on CPU1")
            value = int(d["snapshots"])
        first, previous = limits.get(event, (value, value))
        if value < previous:
            raise ValueError(f"counter rolled back in {event}")
        limits[event] = first, value
    for event in ("gx2_resident", "gx2_topology", "nv2a_worker"):
        first, last = limits.get(event, (0, 0))
        if last <= first:
            raise ValueError(f"no measured race progress in {event}")
        print(event, "race sample delta", last - first)


def resident_lists(path):
    """Check rear reuse and inclusive native timings during the measured race."""
    last = None
    routed = periods = 0
    racing = False
    keys = ("guest_physics_us", "guest_collision_us", "guest_traffic_us",
            "guest_render_us", "guest_wait_us")
    for line in path.open(encoding="utf-8", errors="replace"):
        if line.startswith("telemetry=td_pilot phase=6 "):
            racing = True
            routed = periods = 0
        if not line.startswith(("telemetry=rear_sector ", "telemetry=td_intervals ")):
            continue
        values = {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", line)}
        if line.startswith("telemetry=rear_sector "):
            value = values["shared"]
            size = values["recorded_bytes"]
            if last is not None and value <= last:
                raise ValueError("non-increasing rear reuse count")
            if racing and last is not None and 0 < size <= 512 and size % 32 == 0:
                routed += 1
            last = value
        elif racing and values["render_calls"] == 120 and all(k in values for k in keys):
            if values["guest_render_us"] and values["guest_physics_us"]:
                periods += 1
    if routed < 1 or periods < 2:
        raise ValueError(f"incomplete rear list / native profile evidence: {routed}, {periods}")
    print(f"rear resident list samples={routed} native intervals={periods}")


def packet_routes(path, minimum=1980):
    """Reject missing samples, idle renderers, or even one scalar END."""
    start = previous = None
    racing = False
    runs = spans = None
    with path.open(encoding="utf-8", errors="replace") as lines:
        for line in lines:
            if line.startswith("telemetry=td_pilot phase=6 "):
                racing = True
            if not line.startswith(("telemetry=gx2_runs ", "telemetry=gx2_spans ",
                                    "telemetry=pb_routes ", "telemetry=pb_origin ",
                                    "telemetry=pb_overflow ")):
                continue
            if line.startswith(("telemetry=pb_origin ", "telemetry=pb_overflow ")):
                raise ValueError("scalar END or audit overflow: " + line.strip())
            values = {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", line)}
            if line.startswith("telemetry=gx2_runs "):
                runs = values
                continue
            if line.startswith("telemetry=gx2_spans "):
                spans = values
                continue
            flip = values["flips"]
            if flip != (previous[0] if previous else 0) + 60:
                raise ValueError(f"missing packet interval at {flip}")
            if not runs or not spans or runs["flips"] != flip or spans["flips"] != flip:
                raise ValueError(f"incomplete packet evidence at {flip}")
            if values["scalar_draws"] or values["legacy_mesh"]:
                raise ValueError(f"legacy draw at {flip}")
            sample = (flip, values["tagged_mesh"], values["folded_batches"],
                      runs["triangles"], runs["strips"], runs["quads"],
                      runs["lines"], runs["packets"], runs["empty"],
                      spans["submitted"], spans["cube"])
            if previous and any(a < b for a, b in zip(sample, previous)):
                raise ValueError(f"packet counters decreased at {flip}")
            previous = sample
            if racing and not start:
                start = sample
    if not start or previous[0] - start[0] < minimum:
        raise ValueError("insufficient measured race flips")
    delta = [a - b for a, b in zip(previous, start)]
    if min(delta) <= 0:
        raise ValueError(f"inactive packet route: {delta}")
    print(f"race flips={start[0]}..{previous[0]} scalar_draws=0 legacy_mesh=0 "
          f"tagged={delta[1]} tri_strip_quad_line={sum(delta[3:7])} empty={delta[8]} "
          f"split={delta[9]} split_cube={delta[10]}")


def contracts(folder, native=False, packets=False, resident=False):
    with (folder / "summary.csv").open(encoding="utf-8-sig", newline="") as stream:
        rows = list(csv.DictReader(stream))
    minimum = dict(MINIMUM)
    if native:
        minimum.update(xr_runtime_subset=2035, xr_connected_subset=902,
                       td_indexed_contract=9352)
    if packets:
        minimum.update(xr_connected_subset=1130, xr_runtime_subset=2035,
                       td_indexed_contract=9352)
    if resident:
        minimum.update(xr_connected_subset=1140, xr_adapter_contract=1025,
                       xr_cafe_core_contract=863)
    checked = {}
    for row in rows:
        name = row["Suite"]
        if name in checked or row["Status"] != "PASS" or int(row["Failed"]):
            raise ValueError(f"duplicate or failed suite {name}")
        count = int(row["Checks"])
        if count < minimum.get(name, 1):
            raise ValueError(f"incomplete suite {name} ({count} checks)")
        log = (folder / (name + ".cemu.log")).read_text(errors="replace")
        if not log or re.search(r"Detected error in GPU command buffer|Exception 0x|access violation|coreinit\.exit\([1-9]", log, re.I):
            raise ValueError(f"empty or failed emulator log for {name}")
        if packets and "coreinit.exit(0)" not in log:
            raise ValueError(f"missing successful Cemu exit for {name}")
        checked[name] = count
    missing = MINIMUM.keys() - checked.keys()
    if missing:
        raise ValueError(f"missing suites {sorted(missing)}")
    for report, markers in {
        "xr_adapter_contract.txt": ("mem2_held_mib=512", "rgba8_mip_chains=3"),
        "xr-runtime-subset.txt": ("dma_worker submitted=33 snapshots=32 core=1 slots=3",),
        "td-indexed.txt": ("first_mismatch=00000000",),
    }.items():
        text = (folder / report).read_text(errors="replace")
        for marker in markers:
            if marker not in text:
                raise ValueError(f"{report} lacks {marker}")
    print(f"{len(checked)} suites, {sum(checked.values())} checks")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reports", type=Path)
    parser.add_argument("race", type=Path)
    parser.add_argument("--latte", action="store_true",
                        help="add the per-shader sampling check, including sampled rear VS activity")
    parser.add_argument("--native", action="store_true",
                        help="require pre-gather cache hits, topology reuse and CPU1 snapshots")
    parser.add_argument("--resident", action="store_true",
                        help="require resident rear lists, dispatch timings and memory stress cases")
    parser.add_argument("--packets", action="store_true",
                        help="require 1980 race flips and zero legacy draw submissions")
    args = parser.parse_args()
    if args.packets:
        packet_routes(args.race)
    if args.native:
        native_geometry(args.race)
    if args.resident:
        resident_lists(args.race)
    contracts(args.reports, args.native, args.packets, args.resident)
    check(args.race, "final", dual=True, resume=True, frustum=True,
          wave2=True, sky=True, stop_progress=True, latte=args.latte)
