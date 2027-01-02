"""Check frame map against the local generated call graph without copying code."""
from pathlib import Path
import re
import sys


def check(root):
    header = (Path(__file__).resolve().parents[1] / "src/native/frame_pipeline.h").read_text()
    symbols = dict(re.findall(r"TD_(\w+) = 0x([0-9A-F]{8})", header))
    paths = [
        "MAIN_LOOP MAIN_FRAME_TICK FRAME_UPDATE STEP_WORLD STEP_VEHICLES 00111CD0 CONTACTS 001066A0",
        "STEP_WORLD TRAFFIC_TICK 001A6B40 001A9170",
        "MAIN_FRAME_TICK AUDIO_TICK AUDIO_DISPATCH",
        "MAIN_FRAME_TICK AUDIO_UPDATE AUDIO_DISPATCH 001CD620 0020BEB0 0020B590",
        "0001A6A0 001AE2A0",
        "001AE2A0 RENDER_WORLD RENDER_SECTORS SECTOR_LIST DRAW_INDEXED",
        "001AE2F0 RENDER_WORLD 0003FA20 001ADA40 001AD5E0",
        "RENDER_ATOMICS 00031E10 00031AB0",
    ]
    graph = {}
    for p in root.glob("recomp_????.c"):
        text = p.read_text(encoding="utf-8")
        for va, body in re.findall(r"^void sub_([0-9A-F]+)\(void\)\n\{\n(.*?)^\}", text, re.M | re.S):
            graph[va] = set(re.findall(r"sub_([0-9A-F]+)\b", body))
    edges = set()
    for chain in paths:
        ids = [symbols.get(n, n) for n in chain.split()]
        edges.update(zip(ids, ids[1:]))
    for src, dst in sorted(edges):
        if dst not in graph.get(src, set()):
            raise ValueError(f"Missing edge {src} -> {dst}")
    print(f"{len(edges)} direct edges checked across {len(graph)} functions")


if __name__ == "__main__":
    check(Path(sys.argv[1]))
