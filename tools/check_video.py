"""Verify the paired private Cemu runs before removing the eight SD fixtures."""
import argparse
from pathlib import Path


def verify(path, reference, max_delta=0):
    seen = []
    opened = set()
    different = 0
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith(("error=", "telemetry=mem_fault ", "telemetry=wmv2_error", "telemetry=wmv2_bad_picture")):
            raise ValueError(line)
        if line.startswith("telemetry=wmv2_open "):
            opened.add(int(dict(p.split("=", 1) for p in line.split())["height"]))
        if not line.startswith("telemetry=video_check "):
            continue
        sample = dict(p.split("=", 1) for p in line.split())
        if sample["reference"] != str(reference) or sample["nonzero"] != "1":
            raise ValueError(line)
        if sample["ok"] != "1":
            if (reference or not max_delta or sample.get("complete") != "1"
                    or not 0 < int(sample["peak"]) <= max_delta):
                raise ValueError(line)
            different += int(sample["changed"])
        seen.append((int(sample["height"]), int(sample["sample"])))
    if sorted(seen) != [(h, i) for h in (352, 480) for i in range(4)]:
        raise ValueError(f"{path}: incomplete or duplicate frame comparisons {seen}")
    if max_delta and opened != {352, 480}:
        raise ValueError("Missing WMV2 stream initialization")
    return different


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--max-delta", type=int, choices=(0, 1), default=0)
    args = parser.parse_args()
    verify(args.baseline, 1)
    changed = verify(args.candidate, 0, args.max_delta)
    print(f"8/8 frames within delta {args.max_delta}. Differing bytes: {changed}")
