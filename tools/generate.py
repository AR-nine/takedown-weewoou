"""Build private CafeOS source from the owner's extracted Xbox executable."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

base = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("xbe", type=Path)
parser.add_argument("--out", type=Path, default=base / "private-td")
parser.add_argument("--upstream", type=Path, default=base / "xboxrecomp")
parser.add_argument("--runtime", type=Path, default=base / "xboxrecomp-wiiu")
args = parser.parse_args()
upstream = args.upstream.resolve(strict=True)
tools = args.runtime.resolve(strict=True) / "tools/recomp-cafeos"
xbe = args.xbe.resolve(strict=True)
out = args.out.resolve()
if out.is_relative_to(Path(__file__).resolve().parents[1]):
    parser.error("Choose an output directory outside this repository")
out.mkdir(parents=True, exist_ok=False)
dis, fid, abi, gen = (out / d for d in ("disasm", "func_id", "abi", "gen"))


def run(*cmd):
    subprocess.run([sys.executable, "-B", *cmd], cwd=upstream, check=True,
                   stdout=subprocess.DEVNULL if "tools.xbe_parser" in cmd else None)


run("-m", "tools.xbe_parser", xbe, "--json", out / "analysis.json")
# Indirect entries missed by the automatic function detector on this revision.
seeds = []
if hashlib.sha256(xbe.read_bytes()).hexdigest() == "9f497acd82adb8edfb72cc31aeeb35010b45d32b13a3f1fc6540717ff24d13f9":
    addresses = (0x966F0, 0x347A99, 0x354EA0, 0x362D64, 0x36365F,
                 0x3641DB, 0x364621, 0x364C40, 0x36746F, 0x36A200)
    seed_file = out / "entries.json"
    seed_file.write_text(json.dumps([{"start": f"0x{va:08X}"} for va in addresses]))
    seeds = ["--seed-functions", seed_file]
run("-m", "tools.disasm", xbe, "--analysis-json", out / "analysis.json", "-o", dis, *seeds)
run("-m", "tools.func_id", xbe, "--functions", dis / "functions.json",
    "--xrefs", dis / "xrefs.json", "--strings", dis / "strings.json", "-o", fid)
run("-m", "tools.abi_analysis", xbe, "--disasm-dir", dis, "--func-id-dir", fid,
    "--output-dir", abi)
run(tools / "recomp_cafeos.py", upstream, xbe, "--all", "--split", "250",
    "--disasm-dir", dis, "--func-id-dir", fid, "--abi-dir", abi,
    "--output-dir", out / "recomp", "--gen-dir", gen)
run(tools / "fold_mmx.py", gen)
dispatch = gen / "recomp_dispatch.c"
if "wiiu_register_all_recomp_functions" not in dispatch.read_text(encoding="utf-8"):
    with dispatch.open("a", encoding="utf-8", newline="\n") as f:
        f.write("""
#include "xr_icall.h"
bool wiiu_register_all_recomp_functions(XrIcallTable *calls) {
    for (size_t n = 0; n < g_recomp_table_size; ++n) {
        if (!xr_icall_add_manual(calls, g_recomp_table[n].xbox_va, g_recomp_table[n].func))
            return false;
    }
    return true;
}
""")
print("Generated private input in", gen)
