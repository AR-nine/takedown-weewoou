"""Prepare the optional TDT1 cache for the Xbox texture dictionaries."""
from functools import lru_cache
from pathlib import Path
import os
import struct
import tempfile
import zlib


BC1, BC2, BC3 = 0x0C, 0x0E, 0x0F


def texture_levels(data):
    """Yield linear BC mip levels. P8 and other encodings stay with the game."""
    if len(data) < 16:
        raise ValueError('Truncated dictionary')
    magic, version, count, table = struct.unpack_from('<4I', data)
    if (magic, version, table) != (0x543C0000, 0xBCDEED81, 16):
        raise ValueError('Unsupported dictionary')
    if not count or table + 16*count > len(data):
        raise ValueError('Invalid directory size')
    offsets = [struct.unpack_from('<I', data, table + 16*i + 8)[0] for i in range(count)]
    offsets.append(len(data))
    if offsets[0] < table + 16*count or any(b-a < 128 for a, b in zip(offsets, offsets[1:])):
        raise ValueError('Invalid entry offsets')
    for start, end in zip(offsets, offsets[1:]):
        kind, payload, _, nv = struct.unpack_from('<4I', data, start)
        fmt, width, height = struct.unpack_from('<3I', data, start+52)
        levels = (nv >> 16) & 15
        if (kind != 0x40001 or payload != 128 or fmt not in (BC1, BC2, BC3)
                or (nv >> 8) & 255 != fmt or width != 1 << ((nv >> 20) & 15)
                or height != 1 << ((nv >> 24) & 15) or max(width, height) > 4096
                or not 1 <= levels <= min(13, max(width, height).bit_length())):
            continue
        # A truncated chain is skipped as a unit. Do not hash alignment padding.
        pos = start + payload
        chain = []
        for _ in range(levels):
            size = ((width+3)//4) * ((height+3)//4) * (8 if fmt == BC1 else 16)
            if pos + size > end:
                break
            chain.append((fmt, width, height, data[pos:pos+size]))
            pos += size
            width, height = max(1, width//2), max(1, height//2)
        else:
            yield from chain


def rgb565(word):
    r, g, b = word >> 11, (word >> 5) & 63, word & 31
    return (r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)


@lru_cache(maxsize=4096)
def decode_block(fmt, block):
    """Use the HAL's exact endpoint replication, integer rounding and alpha."""
    a, b, bits = struct.unpack_from('<HHI', block, len(block)-8)
    lo, hi = rgb565(a), rgb565(b)
    punch = fmt == BC1 and a <= b
    if punch:
        colors = [lo, hi, tuple((x+y)//2 for x, y in zip(lo, hi)), (0, 0, 0)]
    else:
        colors = [lo, hi, tuple((2*x+y)//3 for x, y in zip(lo, hi)),
                  tuple((x+2*y)//3 for x, y in zip(lo, hi))]
    if fmt == BC1:
        palette = [bytes((*rgb, 0 if punch and i == 3 else 255))
                   for i, rgb in enumerate(colors)]
        return b''.join(palette[(bits >> (2*i)) & 3] for i in range(16))
    if fmt == BC2:
        alpha = [17*i for i in range(16)]
        selectors, shift = int.from_bytes(block[:8], 'little'), 4
    else:
        u, v = block[:2]
        n = 7 if u > v else 5
        alpha = [u, v] + [((n-i)*u+i*v)//n for i in range(1, n)] + [0, 255]
        selectors, shift = int.from_bytes(block[2:8], 'little'), 3
    mask = (1 << shift)-1
    return bytes(channel for i in range(16) for channel in
                 (*colors[(bits >> (2*i)) & 3], alpha[(selectors >> (shift*i)) & mask]))


def decode_bc(fmt, width, height, raw):
    pixels = bytearray(width * height * 4)
    stride = 8 if fmt == BC1 else 16
    pos = 0
    for y in range(0, height, 4):
        for x in range(0, width, 4):
            tile = decode_block(fmt, raw[pos:pos+stride])
            pos += stride
            length = min(4, width-x)*4
            for row in range(min(4, height-y)):
                dst = ((y+row)*width+x)*4
                pixels[dst:dst+length] = tile[row*16:row*16+length]
    return pixels


def write_aligned(blob, data):
    blob.write(bytes(-blob.tell() % 256))
    offset = blob.tell()
    if offset + len(data) > 0xffffffff:
        raise ValueError('Texture cache exceeds TDT1 file size limit')
    blob.write(data)
    return offset


def prepare_textures(root: Path, dest: Path):
    dest.mkdir(parents=True, exist_ok=True)
    seen = set()
    records = []
    levels = 0
    with tempfile.TemporaryDirectory(dir=dest) as tmp:
        raw_file, idx_file = Path(tmp)/'textures.rgba', Path(tmp)/'textures.idx'
        with raw_file.open('wb') as blob:
            for src in sorted(root.rglob('*')):
                if src.suffix.lower() != '.txd' or not src.is_file():
                    continue
                before = levels
                try:
                    entries = list(texture_levels(src.read_bytes()))
                except ValueError as exc:
                    print(f'Skipping {src}: {exc}', flush=True)
                    continue
                for entry in entries:
                    levels += 1
                    if entry in seen:
                        continue
                    seen.add(entry)
                    fmt, width, height, raw = entry
                    pixels = decode_bc(*entry)
                    records.append((zlib.crc32(raw), fmt, width, height, len(raw),
                                    write_aligned(blob, raw), write_aligned(blob, pixels),
                                    zlib.crc32(pixels)))
                print(f'dictionary={src.name} levels={levels-before}', flush=True)
            size = blob.tell()
        if not records:
            print('No supported DXT levels found. Keeping existing cache.', flush=True)
            return 0
        body = b''.join(struct.pack('>8I', *r) for r in sorted(records))
        idx_file.write_bytes(struct.pack('>4sIII', b'TDT1', len(records), size,
                                         zlib.crc32(body)) + body)
        os.replace(raw_file, dest/raw_file.name)
        os.replace(idx_file, dest/idx_file.name)
    print(f'textures levels={levels} unique={len(records)} bytes={size}', flush=True)
    return len(records)
