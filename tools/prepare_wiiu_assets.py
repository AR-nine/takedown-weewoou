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


def movie_files(root):
    return sorted(p for p in root.rglob('*') if p.is_file() and p.suffix.lower() == '.xmv')


def checked_timeline(out, key):
    """Only index complete TDV1 pairs. The source CRC is checked again in game."""
    idx, raw = out / (key + '.idx'), out / (key + '.264')
    if not idx.is_file() or not raw.is_file() or not 36 <= idx.stat().st_size <= 65536*16+20:
        return None
    data = idx.read_bytes()
    magic, w, h, count = struct.unpack_from('>4sIII', data)
    if (magic != b'TDV1' or not count or count*16+20 != len(data)
            or zlib.crc32(data[:-4]) != int.from_bytes(data[-4:], 'big')):
        return None
    packets = []
    with raw.open('rb') as stream:
        for size, source, length, crc in struct.iter_unpack('>4I', data[16:-4]):
            if (not size or size % 4 or size > 0x80000 or length > 2*1024*1024
                    or (not length and not packets)):
                return None
            au = stream.read(length)
            if len(au) != length or zlib.crc32(au) != crc:
                return None
            packets.append((size, source))
        if stream.read(1):
            return None
    return w, h, packets


def video_variants(out):
    # Intros can share a black I picture. Never guess between two different
    # timelines with identical first *two* packet signatures.
    unique = {}
    for path in sorted(out.glob('*.idx')):
        if not re.fullmatch('[0-9a-f]{8}', path.stem):
            continue
        timeline = checked_timeline(out, path.stem)
        if not timeline or len(timeline[2]) < 2:
            continue
        w, h, packets = timeline
        signature = (w, h, *packets[0], *packets[1])
        if signature not in unique:
            unique[signature] = (path.stem, packets)
        elif unique[signature] and unique[signature][1] != packets:
            unique[signature] = None
    records = [struct.pack('>7I', *sig, int(value[0], 16))
               for sig, value in sorted(unique.items()) if value]
    if len(records) > 4096:
        raise ValueError('Too many alternative video signatures')
    body = b''.join(records)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        path = Path(tmp) / 'variants.bin'
        path.write_bytes(struct.pack('>4sII', b'TDV2', len(records), zlib.crc32(body)) + body)
        publish(path, out / path.name)
    return len(records)


def video(ff, src, out, force=False):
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
    signature = (width, height, [(size, crc) for _, size, crc in packets])
    previous = checked_timeline(out, key)
    if previous and previous != signature:
        # Preserve the first valid pair if the user also prepares a second
        # disc with different content under the same filename.
        fingerprint = b''.join(struct.pack('>II', *entry) for entry in signature[2])
        key = f'{zlib.crc32(fingerprint, int(key, 16)):08x}'
        previous = checked_timeline(out, key)
        if previous and previous != signature:
            raise ValueError('Video variant key collision')
    if previous == signature and not force:
        return f'{src.name} -> {key}.264 verified packets={len(packets)}'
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



def le(data, offset):
    return struct.unpack_from('<I', data, offset)[0]


def music_tracks(path, bank_id):
    # The audited WBND v3 layout contains 22 separate ASF files per bank.
    bank = path.read_bytes()
    if bank[:8] != b'WBND\x03\x00\x00\x00':
        raise ValueError(f'Unsupported XWB version in {path}')
    meta, entries, base = [le(bank, x) for x in (8, 16, 32)]
    if le(bank, meta+4) != 22 or le(bank, meta+24) != 24 or base + le(bank, 36) > len(bank):
        raise ValueError(f'Unsupported XWB table in {path}')
    for i in range(22):
        start, size = struct.unpack_from('<II', bank, entries+24*i+8)
        if start+size > le(bank, 36):
            raise ValueError('XWB track extends past the audio region')
        yield bank_id*22+i, bank[base+start:base+start+size]


def audio(ff, dest, track, asf):
    if asf[:16] != bytes.fromhex('3026b2758e66cf11a6d900aa0062ce6c'):
        raise ValueError('Missing ASF header')
    header = struct.unpack_from('<Q', asf, 16)[0]
    count = struct.unpack_from('<Q', asf, header+40)[0]
    if not 1 <= count <= 4096 or header+50+7468*count != len(asf):
        raise ValueError('Unsupported ASF packet geometry')
    records = []
    for i in range(count):
        offset = header+50+i*7468
        packet = asf[offset:offset+7468]
        if packet[:6] != bytes.fromhex('820000085d0a') or le(packet, 19) != 7431:
            raise ValueError('Expected one 7431-byte WMAV2 block per packet')
        block = packet[27:27+7431]
        # The first packet lacks the preceding reservoir frame and the
        # decoder trims two synthesis frames. Flush emits one final frame.
        frames = 2048*((block[0] & 15) - (3 if i == 0 else 0))
        if frames < 0:
            raise ValueError('Invalid WMAV2 packet duration')
        records.append((zlib.crc32(block), frames))
    records.append((0, 2048))
    pcm = subprocess.run([ff, '-loglevel', 'error', '-xerror', '-i', 'pipe:0',
                          '-map', '0:a:0', '-ar', '44100', '-ac', '2',
                          '-f', 's16le', '-'], input=asf, stdout=subprocess.PIPE,
                         check=True).stdout
    if len(pcm) != 4*sum(n for _, n in records):
        raise ValueError(f'Unexpected decoded length for track {track}')
    index = bytearray(struct.pack('>4sIII', b'TDA1', track, 44100, count))
    pos = 0
    for key, n in records:
        index.extend(struct.pack('>III', key, n, zlib.crc32(pcm[pos:pos+4*n])))
        pos += 4*n
    key = f'{records[0][0]:08x}'
    with tempfile.TemporaryDirectory(dir=dest) as tmp:
        raw, idx = Path(tmp)/'raw', Path(tmp)/'index'
        raw.write_bytes(pcm)
        idx.write_bytes(index + struct.pack('>I', zlib.crc32(index)))
        publish(raw, dest / (key + '.pcm'))
        publish(idx, dest / (key + '.idx'))
    print(f'track={track} key={key} packets={count} frames={pos//4}', flush=True)
    return key


def prepare_audio(ff, root, dest):
    names = {p.name.lower(): p for p in root.rglob('*') if p.suffix.lower() == '.xwb'}
    dest.mkdir(parents=True, exist_ok=True)
    keys = set()
    for bank_id in range(2):
        name = f'_eatrax{bank_id}.xwb'
        if name not in names:
            raise ValueError(f'Missing {name} under {root}')
        for track, asf in music_tracks(names[name], bank_id):
            key = audio(ff, dest, track, asf)
            if key in keys:
                raise ValueError('Ambiguous first WMAV2 block')
            keys.add(key)
    print(f'Validated {len(keys)} stereo streams')


def prepare(args):
    root, out = args.game.resolve(), args.output.resolve()
    if not root.is_dir() or root == out:
        raise ValueError('Expected an extracted disc and a separate cache directory')
    ff = args.ffmpeg
    target = args.reencode_video
    if target and args.only != 'video':
        raise ValueError('--reencode-video requires --only video')
    if args.only in ('all', 'textures'):
        from prepare_textures import prepare_textures
        prepare_textures(root, out/'textures')
    if args.only in ('all', 'audio'):
        prepare_audio(ff, root, out/'audio')
    if args.only in ('all', 'video'):
        files = movie_files(root)
        if target:
            files = [p for p in files if p.name.casefold() == target.casefold()]
            if not files:
                raise ValueError(f'Missing XMV basename {target!r} under {root}')
        if not files:
            raise ValueError('Missing videos')
        dest = out / 'video'
        dest.mkdir(parents=True, exist_ok=True)
        with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
            # Serialize basename collisions. Distinct keys can be encoded in parallel.
            primary, extra = {}, []
            for path in files:
                key = asset_id(path.name)
                if key in primary:
                    extra.append(path)
                else:
                    primary[key] = path
            work = {pool.submit(video, ff, path, dest, force=bool(target)): path for path in primary.values()}
            failed = []
            for result in concurrent.futures.as_completed(work):
                try:
                    print(result.result(), flush=True)
                except (ValueError, OSError, subprocess.CalledProcessError) as exc:
                    print('Failed', work[result], exc, getattr(exc, 'stderr', b'')[-300:])
                    failed.append(work[result])
            if failed:
                raise SystemExit(f'{len(failed)} video failures')
        for path in extra:
            print(video(ff, path, dest, force=bool(target)), flush=True)
        print(f'Validated {len(files)} video timelines, {video_variants(dest)} unique signatures')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', type=Path, help='Directory containing default.xbe')
    parser.add_argument('--output', type=Path, default=Path('wiiu_cache'))
    parser.add_argument('--only', choices=['all', 'video', 'audio', 'textures'], default='all')
    parser.add_argument('--ffmpeg', default=shutil.which('ffmpeg') or 'ffmpeg')
    parser.add_argument('--jobs', type=int, choices=range(1, 9), default=2)
    parser.add_argument('--reencode-video', metavar='NAME.xmv',
                        help='With --only video, encode only this basename, even if already cached')
    prepare(parser.parse_args())
