"""Small synthetic inputs only. Run with python tools/test_preparation.py."""
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch
from types import SimpleNamespace
import zlib

from prepare_textures import BC1, BC2, BC3, decode_bc, prepare_textures, texture_levels
from prepare_wiiu_assets import prepare, asset_id, checked_timeline, movie_files, music_tracks, video_variants


class TestPreparation(unittest.TestCase):
    def test_keys(self):
        self.assertEqual(asset_id('Menu.xmv'), asset_id('MENU.XMV'))
        self.assertNotEqual(asset_id('Menu.xmv'), asset_id('Menu2.xmv'))
        self.assertEqual(asset_id('TrD_ENG.xmv'), '89b17dbb')

    def test_nested_movie_names(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            files = [root/'ovid/TrD_ENG.xmv', root/'extras/intro/TrD_ENG.XmV']
            for path in files:
                path.parent.mkdir(parents=True)
                path.touch()
            (root/'ovid/other.xmv.bak').touch()
            self.assertEqual(movie_files(root), sorted(files))

    def test_reencode_one_video(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / 'disc'
            (root / 'ovid').mkdir(parents=True)
            movie = root / 'ovid/TrD_ENG.xmv'
            movie.touch()
            (root / 'ovid/cri_rw30.xmv').touch()
            args = SimpleNamespace(game=root, output=Path(tmp)/'cache', only='video',
                                   jobs=1, ffmpeg='ffmpeg', reencode_video='trd_eng.XMV')
            encodes = []

            def run(cmd):
                self.assertEqual(cmd[cmd.index('-i')+1], movie)
                if 'framehash' in cmd:
                    return SimpleNamespace(stdout=b'#dimensions 0: 640x352\n#tb 0: 1/1000\n'
                                                  b'0, 0, 0, 1, 8, 12345678\n')
                encodes.append(movie)
                cmd[-1].write_bytes(b'\0\0\0\1\x09' + bytes([len(encodes)]))
                return SimpleNamespace(stderr=b'n: 0 pts: 0')

            with patch('prepare_wiiu_assets.run', side_effect=run):
                prepare(args)
                prepare(args)
                self.assertEqual(encodes, [movie, movie])
                self.assertTrue((args.output/'video/89b17dbb.264').read_bytes().endswith(b'\2'))
                args.reencode_video = 'missing.xmv'
                with self.assertRaisesRegex(ValueError, 'Missing XMV'):
                    prepare(args)
                args.only = 'all'
                with self.assertRaisesRegex(ValueError, 'requires --only video'):
                    prepare(args)

    def test_movie_variants(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)

            def write_pair(key, height, second, third):
                raw = b'firstlast'
                records = [(1508, 0x350e15d7, 5, zlib.crc32(raw[:5])),
                           (8, second, 0, 0),  # repeated picture
                           (36, third, 4, zlib.crc32(raw[5:]))]
                idx = struct.pack('>4sIII', b'TDV1', 640, height, len(records))
                idx += b''.join(struct.pack('>4I', *entry) for entry in records)
                (root/(key+'.264')).write_bytes(raw)
                (root/(key+'.idx')).write_bytes(idx+struct.pack('>I', zlib.crc32(idx)))

            write_pair('00000001', 480, 1, 3)
            write_pair('00000002', 480, 2, 3)
            write_pair('00000003', 352, 1, 3)
            self.assertEqual(video_variants(root), 3)
            body = (root/'variants.bin').read_bytes()
            self.assertEqual(struct.unpack_from('>4sII', body),
                             (b'TDV2', 3, zlib.crc32(body[12:])))
            self.assertEqual(list(struct.iter_unpack('>7I', body[12:])), [
                (640, 352, 1508, 0x350e15d7, 8, 1, 3),
                (640, 480, 1508, 0x350e15d7, 8, 1, 1),
                (640, 480, 1508, 0x350e15d7, 8, 2, 2)])
            # A shared pair of packets with divergent tails cannot identify a movie.
            write_pair('00000004', 480, 1, 4)
            self.assertEqual(video_variants(root), 2)
            (root/'00000002.264').write_bytes(b'firstlost')
            self.assertIsNone(checked_timeline(root, '00000002'))
            self.assertEqual(video_variants(root), 1)
            (root/'00000003.idx').write_bytes(b'TDV1')
            self.assertEqual(video_variants(root), 0)

    def test_bc(self):
        red = struct.pack('<HHI', 0xf800, 0x001f, 0)
        self.assertEqual(decode_bc(BC1, 3, 2, red), bytes.fromhex('ff0000ff')*6)
        self.assertEqual(decode_bc(BC1, 1, 1, struct.pack('<HHI', 0, 65535, 3)), bytes(4))
        self.assertEqual(decode_bc(BC2, 1, 1, bytes([9])+bytes(7)+red), bytes.fromhex('ff000099'))
        self.assertEqual(decode_bc(BC3, 1, 1, bytes([255, 0, 2])+bytes(5)+red),
                         bytes((255, 0, 0, 218)))

    def test_index(self):
        # Two entries refer to identical compressed content at different offsets.
        raw = struct.pack('<HHI', 0x07e0, 0, 0)
        d = bytearray(640)
        struct.pack_into('<4I', d, 0, 0x543c0000, 0xbcdeed81, 2, 16)
        for i, start in enumerate((128, 384)):
            struct.pack_into('<I', d, 24+16*i, start)
            struct.pack_into('<4I', d, start, 0x40001, 128, 0, 0x02210c00)
            struct.pack_into('<3I', d, start+52, BC1, 4, 4)
            d[start+128:start+136] = raw
        self.assertEqual(len(list(texture_levels(d))), 2)
        self.assertEqual(len(list(texture_levels(d[:513]))), 1)
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root/'test.txd').write_bytes(d)
            self.assertEqual(prepare_textures(root, root/'output'), 1)
            index = (root/'output/textures.idx').read_bytes()
            blob = (root/'output/textures.rgba').read_bytes()
            self.assertEqual(struct.unpack_from('>4sIII', index),
                             (b'TDT1', 1, len(blob), zlib.crc32(index[16:])))
            rgba = bytes.fromhex('00ff00ff')*16
            self.assertEqual(struct.unpack_from('>8I', index, 16),
                             (zlib.crc32(raw), BC1, 4, 4, 8, 0, 256, zlib.crc32(rgba)))
            self.assertEqual(blob[:8], raw)
            self.assertEqual(blob[256:], rgba)

    def test_unsupported_banks(self):
        with tempfile.TemporaryDirectory() as tmp:
            file = Path(tmp)/'test.xwb'
            file.write_bytes(b'WBND'+bytes(40))
            with self.assertRaises(ValueError):
                list(music_tracks(file, 0))


if __name__ == '__main__':
    unittest.main()
