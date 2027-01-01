"""Validate the audio and race differential replays in one local TD_CHECK log."""
import argparse
from pathlib import Path

RACE = {
    "0017F7E0", "001AFF70",
    "001CF153", "001B2940",
    "001B23F0", "001B0F00", "001B1050", "000367C0",
    "00034130", "001ADA40", "0003A840", "00044170", "001C7710",
}
KERNELS = RACE | {"0030780D", "0030B61B", "0030B817"}


def verify(lines, required=KERNELS):
    samples = {va: [] for va in required}
    for line in lines:
        if not line.startswith("telemetry=kernel_check "):
            continue
        fields = dict(pair.split("=", 1) for pair in line.split() if "=" in pair)
        va = fields["va"].upper()
        if va not in KERNELS:
            continue
        if (fields["result"] != "0" or int(fields["bytes"]) <= 0
                or fields["pos"] != fields["bytes"]):
            raise ValueError(line.strip())
        if va in samples:
            samples[va].append(int(fields["sample"]))
    # Successful intermediate calls are silent. Every mismatch is logged.
    for va, seen in sorted(samples.items()):
        if seen != [1, 8]:
            raise ValueError(f"{va} expected one complete run, got {seen}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--native-wma", action="store_true",
                        help="require all race hooks when native WMAv2 bypasses guest audio")
    args = parser.parse_args()
    required = RACE if args.native_wma else KERNELS
    with args.log.open(encoding="utf-8", errors="replace") as stream:
        verify(stream, required)
    print(f"{len(required)} specialized hooks passed eight sampled calls each.")
