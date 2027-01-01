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


def inject_drain(source, threshold):
    # Private test image only. Model retirement of A before the guest
    # observes its completion. B must drain normally through the mixer.
    decl = 'static void refill_locked(XrApuMmio *a,unsigned h);'
    store = 'xr_guest_store(a->m,p->notify[bank],2,0x0101);'
    if source.count(decl) != 1 or source.count(store) != 1:
        raise ValueError("Unexpected SSL completion path")
    source = source.replace(decl, decl + '\nstatic bool vp_write(XrApuMmio *,uint32_t,uint32_t);')
    return source.replace(store, store + """
            static bool injected;
            if (!injected && p->h==0x46 && bank==0 && r->generation &&
                a->clock.ssl_packets>=THRESHOLDu && (a->ssl[p->h][1]&255)) {
                uint32_t saved=a->reg[NV_PAPU_FECV/4];
                a->reg[NV_PAPU_FECV/4]=p->h;
                injected=vp_write(a,NV1BA0_PIO_SET_VOICE_SSL_A,0) &&
                    xr_guest_store(a->m,p->notify[0]+1,1,0x80);
                a->reg[NV_PAPU_FECV/4]=saved;
                xr_telemetry_note("telemetry=td_test_drain voice=0046 generation=%u packet=%u injected=%u",
                                  r->generation,a->clock.ssl_packets,(unsigned)injected);
            }""".replace("THRESHOLD",str(threshold)))


def verify_drain(lines):
    """Require real progress on the injected source, before any restart."""
    generation = None
    repaired = resumed = racing = False
    first, latest = {}, {}
    for line in lines:
        if line.startswith("telemetry=td_pilot phase=6 "):
            racing = True
        if not line.startswith("telemetry="):
            continue
        fields = dict(re.findall(r"(\w+)=(\S+)", line))
        event = fields.get("telemetry")
        if event == "td_test_drain":
            if not racing or generation or fields.get("injected") != "1" or fields.get("voice") != "0046":
                raise ValueError("Expected one injected music drain during the LAN drive")
            generation = fields["generation"]
            if not int(generation):
                raise ValueError("No live source during injection")
        if not generation:
            continue
        if event in ("td_wma_open", "td_wma_eof") or (
                event in ("apu_voice_idle", "apu_voice_on") and fields.get("handle") == "0046"):
            break
        if fields.get("voice") == "0046" and fields.get("generation") == generation:
            if event == "ssl_refill_irq" and not resumed:
                expected = dict(bank="0", outstanding="2", status_a="8001", status_b="0101",
                                repaired="1", empty_head="1")
                repaired |= all(fields.get(k) == v for k, v in expected.items())
            if event == "ssl_refill_resumed" and repaired and int(fields["frames"]) > 0:
                resumed = True
        if not resumed:
            continue
        if event == "td_wma_cost":
            latest["wma"] = int(fields["packets"])
        elif event == "apu_clock":
            latest["ssl"] = int(fields["ssl_packets"])
        elif event == "td_ssl" and fields.get("voice") == "0046":
            latest["pcm"] = int(fields["active"])
            latest["banks"] = int(fields["banks"])
        if len(latest) == 4 and not first:
            first = latest.copy()
    if not first or not all(latest[k] > v for k, v in first.items()):
        raise ValueError(f"No confirmed recovery on generation {generation}, "
                         f"repaired={repaired}, resumed={resumed}, {first} -> {latest}")
    print("Same-source drain recovered", generation, first, "->", latest)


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


def latest_launch(path):
    """The UDP receiver appends runs. Never mix different builds."""
    with path.open("rb") as raw:
        offset = 0
        for line in raw:
            if line.startswith(b"telemetry=boot stage=telemetry.ready"):
                offset = raw.tell()
        raw.seek(offset)
        for line in raw:
            yield line.decode("utf8", errors="replace")


def verify_tempo(lines):
    """Check one uninstrumented LAN race, including partial five-second windows."""
    track = race = False
    output = windows = drains = reserves = single = 0
    silent_prefills = 0
    wall = []
    for line in lines:
        if line.startswith(("telemetry=vfs_return ", "telemetry=heartbeat ")) and "status=00000000" in line:
            track |= "crash1.rws" in line
            race |= track and ("ident0.awd" in line or "ident1.awd" in line)
        if not race:
            continue
        if line.startswith("telemetry=apu_clock "):
            if re.search(r"ssl_(?:paced|burst)_periods=[1-9]", line):
                raise ValueError("Mixer still reports PCM extension")
        if not line.startswith("telemetry=td_tempo voice=0046 "):
            continue
        sample = {k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", line)}
        src, ax = sample["source_frames"], sample["ax_frames"]
        # The LAN count omits the fractional part of the Q16 delta.
        if sample["hz"] != 44100 or abs(160*src - 147*ax) >= 160:
            raise ValueError(f"Incorrect 147/160 phase advance: {line}")
        if ax and sample["active_milli"] != 1000:
            raise ValueError(f"Playback pitch changed: {line}")
        if sample["wall_ms"] <= 0:
            raise ValueError(f"Invalid clock window: {line}")
        estimated = src * 1000000 / (44100 * sample["wall_ms"])
        if abs(estimated - sample["wall_milli"]) > 1:
            raise ValueError(f"Inconsistent wall clock: {line}")
        # Disabled or paused voices legitimately emit zero frames. A full
        # second of prefill attempts in each of two silent windows means
        # a producer is still waiting, even if drains has stopped changing.
        if not ax and sample.get("prefill_periods", 0) >= 1500:
            silent_prefills += 1
            if silent_prefills >= 2:
                raise ValueError("Voice 0046 stuck waiting for a second SSL bank")
        else:
            silent_prefills = 0
        single += sample.get("single_bank_starts", 0)
        output += ax
        drains += sample["drains"]
        reserves += sample.get("reserves", 0)
        if ax:
            windows += 1
            wall.append(sample["wall_milli"])
    if wall:
        print(f"voice=0046 windows={windows} ax_frames={output} active_milli=1000 "
              f"wall_milli={min(wall)}..{max(wall)} drains={drains} reserves={reserves} "
              f"single_bank_starts={single}")
    if output < 60 * 48000:
        raise ValueError("Need 60 seconds of accepted music from one crash1.rws LAN run")
    if drains:
        raise ValueError("Music ran out of source PCM during the race")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", type=Path)
    parser.add_argument("--emit", type=Path, help="generate a private instrumented mixer outside the port")
    parser.add_argument("--active-only", action="store_true",
                        help="diagnostic only: exclude explicit voice shutdowns")
    parser.add_argument("--drain", action="store_true",
                        help="inject or verify the empty A / completed B race on a private LAN run")
    parser.add_argument("--tempo", action="store_true",
                        help="verify native music rate and drains in the latest regular LAN run")
    args = parser.parse_args()
    if args.tempo:
        if args.emit or args.drain or args.active_only:
            parser.error("--tempo uses a regular LAN image without probe options")
        verify_tempo(latest_launch(args.path))
    elif args.emit:
        if args.emit.resolve().is_relative_to(Path(__file__).resolve().parents[1]):
            parser.error("Use a private build directory")
        source = instrument(args.path.read_text(encoding="utf8"))
        if args.drain:
            source = inject_drain(source, 230)
        with args.emit.open("x", encoding="utf8") as output:
            output.write(source)
    else:
        lines = args.path.read_text(errors="replace").splitlines()
        if args.drain:
            verify_drain(lines)
        verify(lines, active_only=args.active_only)
