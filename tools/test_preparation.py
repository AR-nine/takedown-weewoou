"""Small synthetic inputs only. Run with python tools/test_preparation.py."""
from pathlib import Path
import struct
import tempfile
import unittest
import zlib

from prepare_textures import BC1, BC2, BC3, decode_bc, prepare_textures, texture_levels
from prepare_wiiu_assets import asset_id, music_tracks


class TestPreparation(unittest.TestCase):
    def test_keys(self):
        self.assertEqual(asset_id('Menu.xmv'), asset_id('MENU.XMV'))
        self.assertNotEqual(asset_id('Menu.xmv'), asset_id('Menu2.xmv'))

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
