"""Validate one private Cemu WMA comparison or natural track transition."""
import argparse
from pathlib import Path
import re


def value(line, key):
    match = re.search(rf"\b{key}=(\d+)\b", line)
    if not match:
        raise ValueError(f"Missing {key}: {line}")
    return int(match[1])


def check_pcm(lines):
    aligned = windows = 0
    for line in lines:
        if line.startswith("telemetry=td_wma_alignment "):
            if " shift=0 " not in line or not value(line, "energy"):
                raise ValueError(line)
            aligned += 1
        if line.startswith("telemetry=td_wma_check "):
            if value(line, "max_error") > 1:
                raise ValueError(line)
            if value(line, "frames") >= 32768 and value(line, "nonzero") > 0:
                windows += 1
    if not aligned or not windows:
        raise ValueError("Need aligned non-silent PCM in a TD_WMA_CHECK build")
    print("S16 comparison, tolerance 1 LSB:", aligned, "alignments,", windows, "checkpoints")


def check_transition(lines):
    """Require the same player to start a different track after natural EOF.

    A 48 kHz DJ interlude is allowed but cannot satisfy the music test.
    The private mixer counts the contribution of voice 0046 alone.
    """
    race = ended = idle = ack = read = voice = False
    current = previous = candidate = None
    packets = active = banks = 0
    playback = False
    samples = []
    restart = None
    for line in lines:
        if "crash1.rws" in line and "status=00000000" in line:
            race = True
        if not race:
            continue
        if line.startswith("telemetry=probe_short_stream "):
            raise ValueError("Short-stream fixture cannot prove a natural transition")
        if line.startswith("telemetry=apu_clock "):
            packets = value(line, "ssl_packets")
        if line.startswith("telemetry=td_ssl voice=0046 "):
            active, banks = value(line, "active"), value(line, "banks")
        if line.startswith("telemetry=td_wma_eof ") and current is not None:
            if value(line, "partial") or not value(line, "blocks"):
                raise ValueError(line)
            previous = current
            ended = True
            idle = ack = read = voice = False
            candidate = None
        if line.startswith("telemetry=apu_voice_idle handle=0046"):
            idle = ended and not ack
            voice = False
        if line.startswith("telemetry=ssl_idle_ack voice=0046 ") and idle:
            ended = False
            ack = value(line, "reads") == 3 and not (value(line, "a") or value(line, "b"))
            idle = False
            read = False
        if line.startswith("telemetry=wavebank_read ") and ack:
            read |= "status=00000000" in line and value(line, "done") > 0
        if line.startswith("telemetry=td_wma_open "):
            current = value(line, "track") if value(line, "block") == 7431 else None
            playback |= current is not None
            candidate = None
            voice = False
            if (ack and read and current is not None and current < 44 and
                    previous is not None and previous < 44 and current != previous):
                candidate = current
            # The DJ file and the music entry have separate read handles.
            read = False
        if line.startswith("telemetry=apu_voice_on handle=0046 ") and "stream_pcm" in line:
            voice = candidate is not None
            before = (packets, active, banks)
        if playback and line.startswith("telemetry=heartbeat "):
            samples.append((value(line, "elapsed_ms"), packets, active, banks))
            if (not restart and voice and
                    all(a > b for a, b in zip((packets, active, banks), before))):
                restart = (previous, candidate, samples[-1])
    if restart is None:
        raise ValueError("No confirmed EOF -> idle ACK -> XWB read -> new track -> fresh PCM")
    if samples[-1][0] - restart[2][0] < 30000:
        raise ValueError("Need 30 seconds of follow-up after the second song starts")
    # Include interludes, collisions and every idle interval after music
    # starts. The separate check_ssl.py also covers the pre-race intro.
    end = windows = 0
    for start in samples:
        while end < len(samples) and samples[end][0] - start[0] < 30000:
            end += 1
        if end == len(samples):
            break
        final = samples[end]
        if final[0] - start[0] > 33000 or any(a >= b for a, b in zip(start[1:], final[1:])):
            raise ValueError(f"Missing stream progress {start} -> {final}")
        windows += 1
    print("Track", restart[0], "->", restart[1], windows, "rolling 30s windows,",
          "elapsed ms/packets/active periods/banks", restart[2], "->", samples[-1])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--transition", action="store_true")
    args = parser.parse_args()
    lines = args.log.read_text(encoding="utf8", errors="replace").splitlines()
    for line in lines:
        if line.startswith(("telemetry=td_wma_error ", "telemetry=td_wma_status ")) or (
            line.startswith("telemetry=td_wma_decode ") and " result=0 " not in line
        ):
            raise ValueError(line)
    (check_transition if args.transition else check_pcm)(lines)
