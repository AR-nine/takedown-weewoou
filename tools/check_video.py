"""Verify the paired private Cemu runs before removing the eight SD fixtures."""
import argparse
from pathlib import Path


def verify(path, reference):
    seen = []
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith(("error=", "telemetry=mem_fault ")):
            raise ValueError(line)
        if not line.startswith("telemetry=video_check "):
            continue
        sample = dict(p.split("=", 1) for p in line.split())
        if (sample["reference"] != str(reference) or sample["nonzero"] != "1"
                or sample["ok"] != "1"):
            raise ValueError(line)
        seen.append((int(sample["height"]), int(sample["sample"])))
    if sorted(seen) != [(h, i) for h in (352, 480) for i in range(4)]:
        raise ValueError(f"{path}: incomplete or duplicate frame comparisons {seen}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    verify(args.baseline, 1)
    verify(args.candidate, 0)
    print("8/8 YUV420 frames matched across the two resolutions.")
