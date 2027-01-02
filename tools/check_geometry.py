"""Check one local LAN build's unmodified Cemu main log. No game files needed."""
import argparse
import math
from pathlib import Path
import re
import struct
import sys

TIMERS = ("guest_us", "nv2a_us", "vsh_interp_us", "vtx_unpack_us", "vtx_submit_us", "gx2_us")
REPLAY = {"000116a0", "00013c60", "000340e0", "00013ca0", "001b2230", "001b24a0"}


def require(test, message):
    if not test:
        raise ValueError(message)


def f32(value):
    return struct.unpack(">f", bytes.fromhex(value))[0]


def check(path, mode, dual=False, resume=False, frustum=False, wave2=False, sky=False, stop_progress=False, latte=False):
    # Use a single, ordered local log. Missing UDP messages make a network
    # capture unsuitable for asserting that every counter was reported.
    groups = {"drive": [], "impact": [], "after": []}
    seen = set()
    samples = set()
    raster_samples = 0
    gpu_peaks = {name: 0 for name in ("matrix_gpu", "screen_gpu", "sprites_gpu", "rear_gpu")}
    uniforms = None
    last = {}
    previous = None
    start = None
    boots = 0
    paused = exited = False
    stop_frame = None
    resume_cursor = None
    with path.open(encoding="utf-8", errors="replace") as log:
        for number, line in enumerate(log, 1):
            require(not line.startswith("error="), f"runtime error at line {number}")
            if not line.startswith("telemetry="):
                continue
            event, _, data = line[10:].partition(" ")
            if stop_progress and event == "td_stop_wait":
                fields = dict(re.findall(r"(\w+)=(\S+)", data))
                if (int(fields["flags"], 16) & int(fields["stop_mask"], 16)
                        and int(fields["state"], 16) == 0 and int(fields["status"], 16)):
                    stop_frame = int(last.get("presented", 0))
            if event == "boot" and data.startswith("stage=main.enter"):
                boots += 1
            if event == "vfs_return" and "crash1.rws" in data.lower() and "status=00000000" in data:
                seen.add("track")
            if event in ("nv2a_walk_rejected", "nv2a_draw_rejected", "mem_fault"):
                raise ValueError(f"{event} at line {number}")
            if wave2 and event in ("td_tempo", "archive_hit", "gx2_list"):
                fields = dict(re.findall(r"(\w+)=([^\s]+)", data))
                if event == "td_tempo":
                    if start is not None and int(fields["source_frames"]) > 0:
                        require(fields["hz"] == "44100" and fields["active_milli"] == "1000",
                                f"unexpected active music rate at {number}")
                        seen.add("tempo")
                elif int(fields["hits"]) > 0 and int(fields["bytes"]) > 0:
                    seen.add(event)
            if latte and start is not None and event in ("gx2_stream32", "gx2_uniforms"):
                fields = dict(re.findall(r"(\w+)=(\d+)", data))
                if event == "gx2_uniforms":
                    now = tuple(int(fields[k]) for k in ("vs_hits", "ps_hits"))
                    if uniforms is None:
                        uniforms = now
                    elif all(end > begin for end, begin in zip(now, uniforms)):
                        seen.add("uniform_reuse")
                else:
                    require(fields.get("raster") == "1" and fields.get("errors") == "0",
                            f"raster shader unavailable or failed at line {number}")
                    require(int(fields["cpu_matrix_vertices"]) == 0 and int(fields["cpu_matrix_draws"]) == 0,
                            f"matrix fallback at line {number}")
                    for name in gpu_peaks:
                        gpu_peaks[name] = max(gpu_peaks[name], int(fields[name]))
                    raster_samples += 1
            if event not in ("td_pilot", "td_camera", "td_projection", "gx2_hd", "nv2a_worker",
                             "gx2_rear", "gx2_aperture", "td_radio_resume", "gx2_batch",
                             "gx2_quad_variant", "gx2_aux", "gx2_rear_hold",
                             "gx2_direct", "gx2_stream80", "gx2_points", "gx2_skin", "td_stream",
                             "runtime_progress", "heartbeat", "gx2_frames", "ax_output", "kernel_check"):
                continue
            v = dict(re.findall(r"(\w+)=([^\s]+)", data))
            if event == "kernel_check":
                require(mode == "replay" and v["result"] == "0", f"unexpected replay at {number}")
                if v["sample"] == "8":
                    samples.add(v["va"].lower())
            if event == "td_pilot" and v.get("phase") == "6" and start is None:
                start = int(v["presented"])
            if event == "gx2_quad_variant" and v.get("matrix_swap") == "1":
                seen.add("scene_matrix")
            if event == "gx2_aux" and v.get("source") == "tv":
                seen.add("mirror")
            if event == "gx2_batch" and int(v["draws"]) > 0:
                seen.add("batch" + v["inline"])
            if start is not None:
                if event == "gx2_aperture" and v["lines"] == "448" and int(v["centered"]) > 0:
                    seen.add("aperture")
                if event == "gx2_rear":
                    require(v.get("target") == "854x480" and v.get("errors") == "0",
                            f"missing independent DRC pass at {number}")
                    if sky:
                        require(v.get("horizon") == "1", f"missing horizon at {number}")
                        count = int(v.get("sky", 0))
                        inside = int(v.get("sky_inside", 0))
                        require(0 <= inside <= count, f"invalid sky count at {number}")
                        if inside and int(v.get("sky_maps", 0)) & 1:
                            seen.add("sky")
                    if int(v["heading"], 16) and int(v["world"]) >= 2 and int(v["objects"]) and int(v["paint"]):
                        seen.add("rear")
                        if "inside" in v:
                            body, inside = int(v["body"]), int(v["inside"])
                            require(0 <= body <= int(v["paint"]) and body <= inside <= int(v["draws"]),
                                    f"invalid rear sample counts at {number}")
                            if body and inside > body:
                                seen.add("rear_frustum")
                if event == "gx2_rear_hold":
                    require(int(v["frame"]) == int(v["source"]) + 1,
                            f"stale rear image at {number}")
                    seen.add("rear_hold")
                if event == "td_radio_resume" and paused and v.get("camera_exit") == "1":
                    exited = v["held"] == "0" and v["player"] in ("1", "2")
                    resume_cursor = None
                if event == "td_stream" and v.get("voice") == "0046":
                    if v["active"] == "0":
                        paused = exited = False
                        resume_cursor = None
                    elif v["paused"] == "1":
                        if not paused:
                            exited = False
                        paused = True
                        resume_cursor = None
                    elif exited:
                        pos = tuple(v[k] for k in ("bank", "seg", "cursor"))
                        if resume_cursor is not None and resume_cursor != pos:
                            seen.add("radio")
                        resume_cursor = pos
                    else:
                        paused = False
            if event == "td_projection":
                require(math.isclose(f32(v["aspect"]), 16/9, rel_tol=1e-5), "wrong lens aspect")
                seen.add("projection")
            if event == "td_camera":
                ratio = f32(v["m11"]) / f32(v["m00"])
                require(math.isclose(ratio, 16/9, rel_tol=1e-5), f"camera ratio {ratio}")
                seen.add("camera")
            if event == "gx2_hd" and v["color"] == v["depth"] == "1280x720":
                seen.add("hd" + v["display"])
            if event == "nv2a_worker" and v["core"] == "1" and v["slots"] == "3" and int(v["snapshots"]):
                seen.add("worker")
            if event == "gx2_direct" and start is not None and int(v["submitted"]):
                seen.add("mesh")
            if event == "gx2_stream80" and int(v["direct"]):
                seen.add("arena")
            if event == "gx2_points" and start is not None and int(v["count"]):
                seen.add("points")
            if event == "gx2_skin" and start is not None and v.get("mode") == "1":
                seen.add("deformation")
            if event == "runtime_progress":
                require(v["top10"] == "off", "disable Top-10 for timing")
            if event in ("td_stream", "runtime_progress", "gx2_frames", "ax_output", "heartbeat"):
                last.update(v)
            if event != "heartbeat" or start is None:
                continue
            row = {k: int(last[k]) for k in (*TIMERS, "elapsed_ms", "presented", "profile_frames", "impacts")}
            if previous and previous["presented"] >= start + 300:
                delta = row["impacts"] - previous["impacts"]
                frames = row["presented"] - previous["presented"]
                ms = row["elapsed_ms"] - previous["elapsed_ms"]
                require(min(delta, frames, ms) >= 0, "non-monotonic counters")
                phase = "impact" if delta else "after" if row["impacts"] else "drive"
                groups[phase].append((frames, ms, row))
            previous = row

    require(boots == 1, "use one complete local boot log")
    expected = {"camera", "projection", "hd0", "hd1", "track", "worker", "points"}
    if latte:
        expected.add("uniform_reuse")
        require(raster_samples >= 5, "too few sampled matrix frames")
        require(all(gpu_peaks.values()), f"missing raster coverage {gpu_peaks}")
        print(f"Latte samples={raster_samples} vertex peaks={gpu_peaks}")
    if mode != "baseline":
        expected |= {"mesh", "deformation"}
    if mode == "final":
        expected.add("arena")
    if wave2:
        expected |= {"tempo", "archive_hit", "gx2_list"}
    if sky:
        expected.add("sky")
    if dual or frustum or sky:
        expected |= {"aperture", "rear", "batch1", "scene_matrix", "mirror"}
    if frustum:
        expected |= {"rear_frustum", "rear_hold"}
    if resume:
        expected.add("radio")
    if mode == "replay":
        require(REPLAY <= samples, f"missing samples {sorted(REPLAY - samples)}")
    require(expected <= seen, f"missing events {sorted(expected - seen)}")
    for key in ("nv2a_rejected", "pb_rejected", "render_errors", "dropped", "queue_overflow", "underruns"):
        require(int(last[key]) == 0, f"{key}={last[key]}")
    if stop_progress:
        end = int(last["presented"])
        require(start is not None and end - start >= 1000 and end > 1639,
                "short race for stop recovery check")
        require(stop_frame is None or end - stop_frame >= 60,
                f"missing progress after inactive stop at {stop_frame}")
    require(groups["impact"], "no impact interval after race frame 300")
    print(f"{path.name}  presented={last['presented']}  accepted={last['nv2a_accepted']}  "
          f"emitter_calls={last['impacts']}  replay={len(samples)}")
    for name, rows in groups.items():
        if not rows:
            continue
        frames = sum(r[0] for r in rows)
        duration = sum(r[1] for r in rows)
        weights = sum(r[2]["profile_frames"] for r in rows)
        require(duration > 0 and weights > 0, f"empty {name} timing")
        timers = [sum(r[2][key] * r[2]["profile_frames"] for r in rows) / weights for key in TIMERS]
        print(f"{name}  frames={frames}  fps={1000*frames/duration:.2f}  " +
              "  ".join(f"{key}={value:.0f}" for key, value in zip(TIMERS, timers)))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("log", type=Path)
    cli.add_argument("--mode", choices=("final", "replay", "baseline"), default="final")
    cli.add_argument("--dual", action="store_true", help="require scene matrix order, TV crop, DRC mirror, rear preview and inline batches")
    cli.add_argument("--resume", action="store_true", help="require voice motion after a camera exit")
    cli.add_argument("--frustum", action="store_true", help="require dual output, single-frame reuse and painted geometry inside the rear frustum")
    cli.add_argument("--wave2", action="store_true", help="check list reuse, archive prefetch hits and active 44.1 kHz tempo")
    cli.add_argument("--sky", action="store_true", help="require an in-frustum rear dome with a live atmosphere map")
    cli.add_argument("--stop-progress", action="store_true",
                     help="require 1,000 race frames and progress after any stalled inactive stop")
    cli.add_argument("--latte", action="store_true",
                     help="require object, screen, point and rear VS draws and uniform reuse in the race")
    args = cli.parse_args()
    try:
        check(args.log, args.mode, args.dual, args.resume, args.frustum, args.wave2, args.sky, args.stop_progress, args.latte)
    except (ValueError, KeyError, OSError, ZeroDivisionError, struct.error) as exc:
        sys.exit(f"Invalid run: {exc}")
