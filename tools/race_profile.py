"""Rank time reported in the per-interval Cemu Top-10. Never extrapolate omitted functions."""
import argparse
from collections import Counter
from pathlib import Path
import re

PHASES = ("guest_us", "nv2a_us", "nv2a_pb_parse_us", "nv2a_state_us",
          "nv2a_vertex_us", "vsh_interp_us", "vtx_unpack_us", "vtx_submit_us",
          "gx2_us", "gx2_draw_us", "gx2_other_us")


def profile(lines, limit=1000, timed=True):
    totals, calls, cost = Counter(), Counter(), Counter()
    running = impact = False
    frames = windows = 0
    for line in lines:
        if line.startswith(("error=", "telemetry=mem_fault ", "telemetry=nv2a_walk_rejected ")):
            raise ValueError(line.strip())
        if line.startswith("telemetry=td_pilot phase=6 "):
            running = True
            continue
        if not running:
            continue
        if line.startswith("telemetry=gx2_points "):
            impact = True
        if not line.startswith("telemetry=runtime_progress "):
            continue
        row = dict(re.findall(r"(\w+)=(\S+)", line))
        n = int(row["profile_frames"])
        if not n:
            continue
        ranks = row.get("top10", "")
        if timed and ranks == "off":
            raise ValueError("Requires a separate XR_PROFILE_TOP10=1 build")
        windows += 1
        frames += n
        for key in PHASES:
            totals[key] += int(row[key]) * n
        for name, count, us in re.findall(r"(sub_[a-fA-F0-9]{8}):(\d+):(\d+)", ranks):
            cost[name] += int(us)
            calls[name] += int(count)
        # Counters are for entire reporting windows. Never split a function
        # sample at an invented frame boundary.
        if frames >= limit and impact:
            break
    if not impact or frames < limit or (timed and not cost):
        raise ValueError(f"incomplete race ({frames} frames, impact={impact})")
    print(f"{frames} profiled frames across {windows} complete intervals")
    for key in PHASES:
        print(f"{key:<20} {totals[key]/frames:10.1f}")
    print("site          reported calls     self us    us/call")
    for name, us in cost.most_common(10):
        print(f"{name:<14} {calls[name]:12} {us:11} {us/calls[name]:10.2f}")
    return frames, totals, cost


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--phases-only", action="store_true")
    parser.add_argument("--frames", type=int, default=1000)
    args = parser.parse_args()
    with args.log.open(encoding="utf-8", errors="replace") as f:
        profile(f, args.frames, not args.phases_only)
