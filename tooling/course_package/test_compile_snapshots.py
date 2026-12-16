import copy
import json
from pathlib import Path
import struct
import unittest
import zlib

from compile_snapshots import compile_snapshot, encode, digest, canonical, public, neutral_ids, decode_terrain, encode_terrain, sky_projection

ROOT = Path(__file__).resolve().parents[2]


class SnapshotTests(unittest.TestCase):
    def test_every_shipped_snapshot_preserves_local_geometry_and_settings(self):
        for path in sorted((ROOT / 'assets/world/courses').glob('*/course.json')):
            with self.subTest(course=path.parent.name):
                safe_id, sections = compile_snapshot(path.parent, '0' * 64)
                manifest = json.loads(sections[1])
                geometry = json.loads(sections[2])
                world = geometry['world']
                world['ground'] = decode_terrain(sections[3])
                vegetation = json.loads(sections[4])
                profile = json.loads(sections[5])
                for key, instances in vegetation.items():
                    owner, kind = key.rsplit('/', 1)
                    restored = copy.deepcopy(instances)
                    for instance, species in zip(restored, profile['species_assignments'][key]):
                        if species is not None:
                            instance['species'] = species
                    target = world if owner == 'world' else geometry['holes'][int(owner.split('/')[1])]
                    target[kind] = restored
                source_id = json.loads(path.read_text())['id']
                original = neutral_ids(public(json.loads((path.parent / 'world.json').read_text())), source_id, safe_id)
                original['projection'] = sky_projection(json.loads((path.parent / 'world.json').read_text())['projection'])
                for key in ('origin', 'cell_size'):
                    value = original['ground'][key]
                    original['ground'][key] = ([struct.unpack('<f', struct.pack('<f', v))[0] for v in value]
                                                if isinstance(value, list) else struct.unpack('<f', struct.pack('<f', value))[0])
                self.assertEqual(world, original)
                course = json.loads(path.read_text())
                for key in ('sky', 'air', 'green_stimp_feet', 'rules', 'carts'):
                    if key in course:
                        self.assertEqual(course[key], profile[key])
                for role in ('sky', 'land'):
                    image = (path.parent / course['backdrop'][role]).read_bytes()
                    asset = profile['render_assets'][role]
                    self.assertEqual(bytes.fromhex(asset['hex']), image)
                    self.assertEqual(asset['sha256'], digest(image))
                    self.assertEqual(asset['bytes'], len(image))
                for index, reference in enumerate(course['holes']):
                    original_hole = neutral_ids(public(json.loads((path.parent / reference).read_text())), source_id, safe_id)
                    self.assertEqual(geometry['holes'][index], original_hole)
                self.assertEqual(manifest['profile_sha256'], digest(sections[5]))

    def test_sky_projection_anonymization(self):
        self.assertEqual(sky_projection(dict(origin_lat=55.387, origin_lon=10.288)),
                         dict(origin_lat=55, origin_lon=10))
        self.assertEqual(sky_projection(dict(origin_lat=-55.7, origin_lon=-10.7)),
                         dict(origin_lat=-56, origin_lon=-11))
        self.assertEqual(sky_projection(dict(origin_lat=12.5, origin_lon=-11.5)),
                         dict(origin_lat=12, origin_lon=-12))
        for latitude, longitude in ((91, 0), (0, -181), (float('nan'), 0)):
            with self.assertRaises(ValueError):
                sky_projection(dict(origin_lat=latitude, origin_lon=longitude))

    def test_container_blocks_and_digest(self):
        sections = {i: canonical({'section': i}) for i in range(1, 7)}
        sections[3] = b'a' * (4 * 1024 * 1024 + 1)
        data = encode(sections)
        self.assertEqual(data, encode(sections))
        self.assertEqual(data[:8], b'MMGCPKG\0')
        version, count = struct.unpack_from('<2I', data, 8)
        self.assertEqual((version, count), (1, 7))
        restored = {i: bytearray() for i in sections}
        for i in range(count):
            at = 16 + 56 * i
            kind, index, codec, offset, size, decoded = struct.unpack_from('<6I', data, at)
            block = zlib.decompress(data[offset:offset + size])
            self.assertEqual(len(block), decoded)
            self.assertEqual(bytes.fromhex(digest(block)), data[at + 24:at + 56])
            self.assertEqual(codec, 1)
            restored[kind].extend(block)
        self.assertEqual(restored, sections)

    def test_binary_terrain_boundaries(self):
        ground = dict(origin=[-0.0, 0.0], cell_size=2.0, columns=2, rows=2,
                      heights_cm=[[-(1 << 63), (1 << 63) - 1], [0, -1]])
        encoded = encode_terrain(ground)
        self.assertEqual(decode_terrain(encoded), ground)
        self.assertEqual(struct.pack('<f', decode_terrain(encoded)['origin'][0]), b'\0\0\0\x80')
        for size in range(len(encoded)):
            with self.assertRaises(ValueError):
                decode_terrain(encoded[:size])
        for offset in (4, 8, 20, 24):
            changed = bytearray(encoded)
            struct.pack_into('<I', changed, offset, 0xffffffff)
            with self.assertRaises(ValueError):
                decode_terrain(changed)
        with self.assertRaises(ValueError):
            decode_terrain(encoded + b'\0')
        for field, value in (('cell_size', float('nan')), ('columns', True)):
            changed = dict(ground, **{field: value})
            with self.assertRaises(ValueError):
                encode_terrain(changed)

    def test_missing_sections_fail(self):
        with self.assertRaises(ValueError):
            encode({1: b'manifest'})


if __name__ == '__main__':
    unittest.main()
