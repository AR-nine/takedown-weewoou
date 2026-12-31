"""Specialize only audited bodies from the user's local translated game."""
import hashlib
from pathlib import Path
import re
import sys

# Fingerprints exclude line ending differences and function declarations.
AUDITED = {
    "0030B61B": "31f755ea769ea78335fd4708b14c80f4db3d0ee60a3929bb829b26e0255fac9c",
    "0030B817": "a777687e1137dc9bc0a824db96c416c380ad345e770cce1e0c35d91063a6c991",
    "003098B5": "97b556c8439a63fed1b264c5cea0360cbf7081f499fea63bd212d13dbf405fe0",
    "0030780D": "bef108e37fcd551ecd5dfd9b1bc7771e3218692834b54af1cf25827b748efd98",
    "0030C891": "f3ee784ec67987f1f44deb938faf17a9797f8e6038ef949a33bfe2bc8c684825",
    "003065CA": "94be4518f6ff3477ee376a31e79afc1a4f29d37db8e7cc597bd1167c77ceb220",
    "00307617": "bebe4d9eae91ab26087ba86a60f8e0e94e877adda38a901c2da548f9822f2199",
    "002CD892": "ddce0345ee768720cef5498d17696cddf2266a9ac384dcdcb2337bef19b7d58b",
    "002CDA91": "03603038588b1c38d4f474d605fb2ee9b865d8a2ae1d050ec3cb5474e9e33ca1",
    "002CE90E": "4c51915dccc70ac5252e9b0ddf45fa15975c9986cb5e66bf39dc02ea5428a535",
    "002CDD43": "37c18fd8b6ad9fd1708ae9b7b07dcaecd180afa0ffa218991b0cf24d7d4b0eec",
    "002CE734": "924a0cdf7090250bedddc3e0ee253fc48ec4798a90c1f6bf8647427bf1b58b5d",
    "002D0798": "4c141ce657ebd511358f2e705a6ec3c9bf7a79f525af5d3bf3948fbc954e0c2b",
    "002D087C": "abe828f712f6a239b1dd22ffb36b1d5d023d06ab05f2d81259cb1c960abb27ba",
    "002D07E5": "d2564b687a3d7792190ae1499c314f890d4d8160e32ec9c9c6e9912b7e19c8b0",
    "002CF788": "a8eb02274c3e8ee6fccaa9081196ebddf1b06c477dc45501cd7910ac1e990729",
    "002CFBF5": "aba10ee0b107c12bb68c280a7a2284b5ae1c607cccf6c8f3ca8c415ac1eb4d6c",
    "002D0ED7": "174eeb3ecf0f59136e7db634f8c452defedcd6a2d486fc338d8aaeea70a03e79",
    "002D1158": "3dee85a0a08d1ae5fc058d999ab06e95b4478228e4bad2dc70cd84f7f8174075",
    "002D18B4": "c1ea4511b53e16789537490283673b2830ebe61eeec09184f33352361f27d1ad",
    "002D1F21": "03f78dd475d56f601c68e9d0c7c95388400d2a86a19cfc706d48a487cbac5429",
}


def emit(path, data):
    if not path.exists() or path.read_text(encoding="utf-8") != data:
        path.write_text(data, encoding="utf-8", newline="\n")


def specialize(body, audit=False, reference=False, audio=False):
    # Cache live register values across loops. Keep x87 state in the runtime.
    # Publish and reload at every external edge, including REP helpers.
    regs = [] if reference else sorted(set(re.findall(
        r"\b(?:e(?:ax|bx|cx|dx|si|di|sp)|x?mm[0-7])\b", body)))
    init = "".join(f"__auto_type t_{k}=g_{k};\n" for k in regs)
    publish = "".join(f"g_{k}=t_{k};" for k in regs)
    reload = "".join(f"t_{k}=g_{k};" for k in regs)
    if regs:
        body = re.sub(r"\b("+"|".join(regs)+r")\b", r"t_\1", body)
    if not reference and re.search(r"MEM_(?:READ|WRITE)S?(?:16|32|F)\(ebp ", body):
        # One checked stack page for repeated aligned frame accesses.
        init += "TdPage page=td_page(_xr_cpu,g_esp);\n"
        reload += "page=td_page(_xr_cpu,g_esp);"
        body = re.sub(r"\bMEM_(READ|WRITE)(S?)(16|32|F)\((ebp [+-] [x0-9A-F-]+)(?=[,)])",
                      r"TD_FRAME_\1\2\3(\4", body)
    if audio and not reference:
        # The two transform buffers, bitstream and PCM destination tend
        # to stay on one page each. Never reuse a pointer across a call.
        for reg in ("t_esi", "t_edi", "t_edx", "t_esp"):
            pat = (r"\bMEM_(READ|WRITE)(S?)(16|32|F)\((" + reg +
                   r"(?: [+-] -?(?:0x[0-9A-Fa-f]+|[0-9]+))?)(?=[,)])")
            if len(re.findall(pat, body)) < (3 if reg == "t_esi" else 4):
                continue
            slot = "span_" + reg
            init += f"TdPage {slot}={{0}};\n"
            reload += f"{slot}=(TdPage){{0}};"
            body = re.sub(pat, rf"TD_STREAM_\1\2\3({slot},\4", body)
    def edge(m):
        call = m[0]
        if audit:
            target = "_icall_target" if "ICALL" in call else "0"
            call = f"TD_EDGE({target}, {call[:-1]});"
        return "do {" + publish + call + reload + "} while (0);"
    body = re.sub(r"(?:RECOMP_ABI_CALL|RECOMP_ICALL_SAFE_AT|xr_recomp_rep_(?:move|store))\([^;]+;", edge, body)
    body = body.replace("return;", "{"+publish+"return;}")
    return body.replace("XR_RECOMP_CONTEXT();", "XR_RECOMP_CONTEXT();\n"+init)


def main(src, out):
    if out.resolve().is_relative_to(Path(__file__).resolve().parents[1]) or out.resolve() == src.resolve():
        raise ValueError("Use a private build directory outside the repository and input tree")
    out.mkdir(parents=True, exist_ok=True)
    includes = ['#include "recomp_funcs.h"\n']
    checks = []
    hooks = []
    for chunk in (86, 89):
        name = f"recomp_{chunk:04}.c"
        unit = (src / name).read_text(encoding="utf-8")
        for va, expected in AUDITED.items():
            if (va.startswith("002")) != (chunk == 86):
                continue
            sig = "void sub_" + va + "(void)\n{\n"
            if unit.count(sig) != 1:
                raise ValueError(f"Missing unique sub_{va}, try -NoHle")
            body = unit.split(sig)[1].split("\n}", 1)[0] + "\n"
            if hashlib.sha256(body.encode()).hexdigest() != expected:
                raise ValueError(f"Changed sub_{va}, try -NoHle")
            unit = unit.replace(sig, sig.replace("sub_", "td_original_"))
            if va in ("00307617", "002CD892"):
                continue
            if va == "002D0798":
                includes.append("static void fast_002D0798(void){ XR_RECOMP_CONTEXT(); TD_NEXT_BIT(); }\n")
                checks.append("static void record_002D0798(TdTape *tape){ XR_RECOMP_CONTEXT(); TD_NEXT_BIT(); }\n")
                checks.append("static void reference_002D0798(TdTape *tape){\n" + body + "}\n")
                hooks.append(f"TD_KERNEL({va})\n")
                continue
            includes.append("static void fast_" + va + "(void){\n" + specialize(body, audio=chunk == 89) + "}\n")
            for tag in ("record", "reference"):
                checks.append("static void " + tag + "_" + va + "(TdTape *tape){\n" +
                              specialize(body, True, tag == "reference", audio=chunk == 89) + "}\n")
            hooks.append(f"TD_KERNEL({va})\n")
        emit(out / name, unit)
    emit(out / "td_kernels.inc", "".join(includes))
    emit(out / "td_checks.inc", "".join(checks))
    emit(out / "td_hooks.inc", "".join(hooks))


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))
