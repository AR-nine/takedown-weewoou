"""Build a private Cemu mixer probe or verify its single-run log."""
import argparse
from pathlib import Path
import re


def instrument(source):
    # 0x46 is the stream seen in the race SSL notification trace. Compare
    # the accumulator around this voice only, before clipping and AX output.
    edits = [
        ("StreamAdvance changes[MCPX_HW_MAX_VOICES];",
         """static unsigned td_periods, td_pcm, td_banks;
    int32_t td_before[64];
    unsigned td_live=0;
    StreamAdvance changes[MCPX_HW_MAX_VOICES];"""),
        ("StreamAdvance p={.h=h,",
         """if(h==0x46)memcpy(td_before,mix,sizeof mix);
        StreamAdvance p={.h=h,"""),
        ("p.played=(uint8_t)j;",
         """if(h==0x46 && j && memcmp(td_before,mix,sizeof mix))td_live=1;
        p.played=(uint8_t)j;"""),
        ("if(!a->submit(pcm,32))return UINT32_MAX;",
         """if(!a->submit(pcm,32))return UINT32_MAX;
    td_pcm+=td_live;
    if(++td_periods%1500==0)
        xr_telemetry_note("telemetry=td_ssl voice=0046 active=%u banks=%u",td_pcm,td_banks);"""),
        ("a->ssl[p->h][bank]=0;", """if(p->h==0x46)td_banks++;
            a->ssl[p->h][bank]=0;"""),
    ]
    for original, replacement in edits:
        if source.count(original) != 1:
            raise ValueError(f"Unexpected mixer version at {original}")
        source = source.replace(original, replacement)
    return source


def verify(lines, *, active_only=False):
    samples = []
    race = track = False
    packets = pcm = banks = None
    idle = False
    restarts = 0
    intervals = 0
    for line in lines:
        # The track can open and close between two heartbeats. The
        # successful VFS return has the same file identity.
        if line.startswith(("telemetry=vfs_return ", "telemetry=heartbeat ")) and "status=00000000" in line:
            track |= "crash1.rws" in line
            race |= track and ("ident0.awd" in line or "ident1.awd" in line)
        if "telemetry=heartbeat " in line:
            if race and None not in (packets, pcm, banks):
                ms = int(re.search(r"elapsed_ms=(\d+)", line)[1])
                samples.append((ms, packets, pcm, banks, idle, restarts))
        elif line.startswith("telemetry=apu_voice_idle handle=0046"):
            idle = True
        elif line.startswith("telemetry=apu_voice_on handle=0046") and "stream_pcm" in line:
            if race and idle:
                restarts += 1
            idle = False
        elif line.startswith("telemetry=apu_clock "):
            packets = int(re.search(r"ssl_packets=(\d+)", line)[1])
        elif line.startswith("telemetry=td_ssl voice=0046 "):
            pcm, banks = map(int, re.search(r"active=(\d+) banks=(\d+)", line).groups())
    if not samples or samples[-1][0]-samples[0][0] < 60000:
        raise ValueError("Need at least 60 seconds of instrumented racing")
    for start in samples:
        end = next((x for x in samples if x[0]-start[0] >= 30000), None)
        if not end:
            break
        # Default test stays strict. Diagnostic mode only evaluates
        # uninterrupted active intervals and requires a full window.
        if active_only and (start[4] or end[4] or start[5] != end[5]):
            continue
        intervals += 1
        if end[0]-start[0] > 33000 or any(a >= b for a, b in zip(start[1:4], end[1:4])):
            raise ValueError(f"No confirmed stream progress {start} -> {end}")
    if not intervals:
        raise ValueError("No complete playback window")
    print("active-only" if active_only else "strict", intervals, "windows,", restarts, "restarts")
    print("elapsed_ms, ssl_packets, active_periods, banks", samples[0][:4], samples[-1][:4])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", type=Path)
    parser.add_argument("--emit", type=Path, help="generate a private instrumented mixer outside the port")
    parser.add_argument("--active-only", action="store_true",
                        help="diagnostic only: exclude explicit voice shutdowns")
    args = parser.parse_args()
    if args.emit:
        if args.emit.resolve().is_relative_to(Path(__file__).resolve().parents[1]):
            parser.error("Use a private build directory")
        with args.emit.open("x", encoding="utf8") as output:
            output.write(instrument(args.path.read_text(encoding="utf8")))
    else:
        verify(args.path.read_text(errors="replace").splitlines(), active_only=args.active_only)
