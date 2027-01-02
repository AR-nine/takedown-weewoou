"""Check local release and LAN binaries, including their actual RPX payloads."""
import argparse
import hashlib
from pathlib import Path
import struct
import zlib


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check(build, app, published=None):
    lan = app == "takedown_lan"
    elf = (build / (app + ".elf")).read_bytes()
    rpx = (build / (app + ".rpx")).read_bytes()
    data = (build / (app + ".wuhb")).read_bytes()
    require(data[:4] == b"WUHB" and data[512:512+len(rpx)] == rpx, "RPX payload mismatch")
    require(rpx[:6] == b"\x7fELF\x01\x02", "expected big endian ELF32")
    count = struct.unpack_from(">H", rpx, 48)[0]
    offset = struct.unpack_from(">I", rpx, 32)[0]
    stride = struct.unpack_from(">H", rpx, 46)[0]
    require(stride >= 40 and 0 < count <= 512, "invalid section header")
    sections = [struct.unpack_from(">10I", rpx, offset+i*stride) for i in range(count)]
    table, = (s for s in sections if s[1] == 0x80000003)
    require(table[5] == count*4, "bad CRC table size")
    crc = struct.unpack_from(f">{count}I", rpx, table[4])
    checked = 0
    loaded = bytearray()
    for i, (_, kind, flags, addr, loc, size, *_) in enumerate(sections):
        if not crc[i]:
            continue
        part = rpx[loc:loc+size]
        require(len(part) == size, "truncated section")
        if flags & 0x08000000:
            length = int.from_bytes(part[:4], "big")
            part = zlib.decompress(part[4:])
            require(len(part) == length, "bad expanded size")
        require(zlib.crc32(part) == crc[i], f"section {i} CRC mismatch")
        if flags & 2:
            loaded.extend(part)
        checked += 1
    require(checked > 0, "no checked sections")
    for image in (elf, loaded):
        for key in (b"td_pilot phase", b"manual=1"):
            require((key in image) == lan, f"{app} pilot policy mismatch")
        require(b"top10=off" in image and b"kernel_check va=" not in image,
                f"{app} profiling policy mismatch")
    if published:
        target = published / "lan-debug" if lan else published
        for ext, content in ((".rpx", rpx), (".wuhb", data)):
            require((target / (app + ext)).read_bytes() == content, "published binary mismatch")
    print(app, checked, "CRC, top10=off, pilot=" + str(lan), hashlib.sha256(data).hexdigest())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("build", type=Path)
    cli.add_argument("--published", type=Path)
    args = cli.parse_args()
    for name in ("takedown_weewoou", "takedown_lan"):
        check(args.build, name, args.published)
