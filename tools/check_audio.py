"""Validate the six audio differential replays in one local TD_CHECK log."""
import argparse
from pathlib import Path

AUDIO = {"0030B61B", "0030B817", "003098B5", "0030780D", "0030C891", "003065CA"}


def verify(lines):
    samples = {va: [] for va in AUDIO}
    for line in lines:
        if not line.startswith("telemetry=kernel_check "):
            continue
        fields = dict(pair.split("=", 1) for pair in line.split() if "=" in pair)
        va = fields["va"].upper()
        if va not in AUDIO:
            continue
        if (fields["result"] != "0" or int(fields["bytes"]) <= 0
                or fields["pos"] != fields["bytes"]):
            raise ValueError(line.strip())
        samples[va].append(int(fields["sample"]))
    # Successful intermediate calls are silent. Every mismatch is logged.
    for va, seen in sorted(samples.items()):
        if seen != [1, 8]:
            raise ValueError(f"{va} expected one complete run, got {seen}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    with args.log.open(encoding="utf-8", errors="replace") as stream:
        verify(stream)
    print("Six audio hooks passed eight sampled calls each.")
