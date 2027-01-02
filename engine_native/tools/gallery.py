"""Install paired Cemu F12 captures without resizing or modifying pixels."""
import argparse
import re
import shutil
import struct
from pathlib import Path


DEST = Path(__file__).resolve().parents[2] / "docs" / "screenshots"
PAIRS = {
    "menu": ("tv_menu.png", "gamepad_menu.png"),
    "race": ("tv_race_720p.png", "gamepad_rear.png"),
    "crash": ("tv_crash_720p.png", "gamepad_crash.png"),
}


def validate(path, size):
    with path.open("rb") as stream:
        header = stream.read(24)
    if (header[:8] != b"\x89PNG\r\n\x1a\n" or header[12:16] != b"IHDR" or
            struct.unpack(">II", header[16:]) != size):
        raise SystemExit(f"Expected a native {size} PNG at {path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for mode in PAIRS:
        parser.add_argument("--" + mode, type=Path, metavar="TV_PNG")
        parser.add_argument("--" + mode + "-pad", type=Path, metavar="DRC_PNG",
                            help="Use the paired DRC file if Cemu timestamped it separately")
    args = parser.parse_args()
    copies = []
    for mode, names in PAIRS.items():
        tv = getattr(args, mode)
        if not tv:
            continue
        # Cemu inserts _GamePad before a same-second sequence suffix.
        stem = re.sub(r"(-\d{2})(_\d+)$", r"\1_GamePad\2", tv.stem)
        drc = getattr(args, mode + "_pad") or tv.with_name(
            (stem if stem != tv.stem else stem + "_GamePad") + ".png")
        validate(tv, (1920, 1080) if mode == "menu" else (1280, 720))
        validate(drc, (854, 480))
        copies.extend(zip((tv, drc), names))
    DEST.mkdir(parents=True, exist_ok=True)
    for src, name in copies:
        shutil.copyfile(src, DEST / name)
    for tv, drc in PAIRS.values():
        validate(DEST / tv, (1920, 1080) if tv == "tv_menu.png" else (1280, 720))
        validate(DEST / drc, (854, 480))
    print("Verified three TV and GamePad pairs")


if __name__ == "__main__":
    main()
