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


def contracts(folder, native=False):
    with (folder / "summary.csv").open(encoding="utf-8-sig", newline="") as stream:
        rows = list(csv.DictReader(stream))
    minimum = dict(MINIMUM)
    if native:
        minimum.update(xr_runtime_subset=2035, xr_connected_subset=902,
                       td_indexed_contract=9352)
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
    args = parser.parse_args()
    if args.native:
        native_geometry(args.race)
    contracts(args.reports, args.native)
    check(args.race, "final", dual=True, resume=True, frustum=True,
          wave2=True, sky=True, stop_progress=True, latte=args.latte)
