"""Build optional private SD caches from an extracted game. No input is modified."""
import argparse
import concurrent.futures
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
import zlib


def run(cmd):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          stdin=subprocess.DEVNULL, check=True)


def publish(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    os.replace(src, dst)


def asset_id(name):
    h = 2166136261
    for b in name.lower().encode('ascii'):
        h = ((h ^ b) * 16777619) & 0xffffffff
    return f'{h:08x}'


def video(ff, src, out):
    # Guest packets include skipped WMV2 P pictures. Retain their place in
    # the timeline even when the decoder returns no new presentation.
    cmd = [ff, '-hide_banner', '-nostdin', '-threads', '1', '-i', src, '-map', '0:v:0']
    meta = run(cmd + ['-c', 'copy', '-f', 'framehash', '-hash', 'CRC32', '-']).stdout.decode()
    width, height = map(int, re.search(r'#dimensions 0:\s*(\d+)x(\d+)', meta).groups())
    if '#tb 0: 1/1000' not in meta or width % 16 or height % 16:
        raise ValueError('Unsupported XMV timing or geometry')
    packets = [(int(row[2]), int(row[4]), int(row[5], 16))
               for line in meta.splitlines() if line.startswith('0,')
               for row in [line.split(',')]]
    if not packets or len(packets) > 65536:
        raise ValueError('Invalid packet count')
    key = asset_id(src.name)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        raw = Path(tmp) / 'movie.264'
        encoded = run(cmd + [
            '-vf', 'settb=1/1000,showinfo=checksum=0', '-fps_mode', 'passthrough',
            '-c:v', 'libx264', '-profile:v', 'baseline', '-level:v', '3.1',
            '-pix_fmt', 'yuv420p', '-threads', '2', '-preset', 'veryfast',
            '-crf', '17', '-bf', '0', '-refs', '1', '-maxrate', '10M',
            '-bufsize', '10M', '-x264-params', 'aud=1:repeat-headers=1:keyint=60',
            '-f', 'h264', raw])
        pts = [int(x) for x in re.findall(rb'\bn:\s*\d+\s+pts:\s*(-?\d+)', encoded.stderr)]
        data = raw.read_bytes()
        aus = [m.start() for m in re.finditer(b'\x00\x00\x00\x01\x09', data)] + [len(data)]
        if len(aus) != len(pts) + 1 or not pts or aus[0] != 0 or pts[0] != packets[0][0]:
            raise ValueError('H.264 access unit mismatch')
        index = bytearray(struct.pack('>4sIII', b'TDV1', width, height, len(packets)))
        frame = 0
        for timestamp, size, crc in packets:
            length = check = 0
            if frame < len(pts) and pts[frame] == timestamp:
                au = data[aus[frame]:aus[frame+1]]
                length, check = len(au), zlib.crc32(au)
                if not 0 < length <= 2*1024*1024:
                    raise ValueError('Invalid access unit size')
                frame += 1
            index.extend(struct.pack('>IIII', size, crc, length, check))
        if frame != len(pts):
            raise ValueError('XMV presentation timestamps do not match decoder')
        idx = Path(tmp) / 'index'
        idx.write_bytes(index + struct.pack('>I', zlib.crc32(index)))
        publish(raw, out / (key + '.264'))
        publish(idx, out / (key + '.idx'))
    return f'{src.name} -> {key}.264 packets={len(packets)} pictures={frame}'


def prepare(args):
    root, out = args.game.resolve(), args.output.resolve()
    if not root.is_dir() or root == out:
        raise ValueError('Expected an extracted disc and a separate cache directory')
    ff = args.ffmpeg
    if args.only in ('all', 'video'):
        files = sorted(p for p in root.rglob('*') if p.suffix.lower() == '.xmv')
        if not files or len({asset_id(p.name) for p in files}) != len(files):
            raise ValueError('Missing videos or duplicate video keys')
        dest = out / 'video'
        dest.mkdir(parents=True, exist_ok=True)
        with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
            work = {pool.submit(video, ff, path, dest): path for path in files}
            failed = []
            for result in concurrent.futures.as_completed(work):
                try:
                    print(result.result(), flush=True)
                except (ValueError, OSError, subprocess.CalledProcessError) as exc:
                    print('Failed', work[result], exc, getattr(exc, 'stderr', b'')[-300:])
                    failed.append(work[result])
            if failed:
                raise SystemExit(f'{len(failed)} video failures')
        print(f'Validated {len(files)} video timelines')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', type=Path, help='Directory containing default.xbe')
    parser.add_argument('--output', type=Path, default=Path('wiiu_cache'))
    parser.add_argument('--only', choices=['all', 'video'], default='all')
    parser.add_argument('--ffmpeg', default=shutil.which('ffmpeg') or 'ffmpeg')
    parser.add_argument('--jobs', type=int, choices=range(1, 9), default=2)
    prepare(parser.parse_args())
