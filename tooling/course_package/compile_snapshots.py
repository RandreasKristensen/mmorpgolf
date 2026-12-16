"""Compile retained shipped snapshots into format-1 packages without acquisition.

This compiler deliberately retains array order: it is part of loaded geometry.
Source identity/projection metadata is excluded from distributable sections.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import zlib

BLOCK = 4 * 1024 * 1024
LIMIT = 512 * 1024 * 1024
PROFILE_KEYS = ('sky', 'air', 'green_stimp_feet', 'rules', 'carts', 'weather_seed')
PRIVATE_KEYS = frozenset(('source', 'projection', 'osm_ref', 'osm_id'))


def canonical(value):
    return json.dumps(value, sort_keys=True, separators=(',', ':'),
                      ensure_ascii=False, allow_nan=False).encode('utf-8')


def public(value):
    if isinstance(value, dict):
        return {k: public(v) for k, v in value.items() if k not in PRIVATE_KEYS}
    if isinstance(value, list):
        return [public(v) for v in value]
    return value


def neutral_ids(value, source_id, safe_id):
    if isinstance(value, dict):
        return {k: (safe_id + v[len(source_id):] if k == 'id' and isinstance(v, str)
                    and v.startswith(source_id) else neutral_ids(v, source_id, safe_id))
                for k, v in value.items()}
    if isinstance(value, list):
        return [neutral_ids(v, source_id, safe_id) for v in value]
    return value


def digest(data):
    return hashlib.sha256(data).hexdigest()


def encode(sections):
    if set(sections) != set(range(1, 7)):
        raise ValueError('all six sections required')
    blocks = [(kind, index // BLOCK, data[index:index + BLOCK])
              for kind, data in sorted(sections.items())
              for index in range(0, len(data), BLOCK)]
    if any(not data for data in sections.values()) or len(blocks) > 4096:
        raise ValueError('invalid section/block count')
    if sum(len(data) for data in sections.values()) > LIMIT:
        raise ValueError('decoded package exceeds safety budget')
    offset = 16 + 56 * len(blocks)
    directory, payload = bytearray(), bytearray()
    for kind, index, data in blocks:
        compressed = zlib.compress(data, 9)
        directory.extend(struct.pack('<6I', kind, index, 1, offset,
                                     len(compressed), len(data)))
        directory.extend(hashlib.sha256(data).digest())
        payload.extend(compressed)
        offset += len(compressed)
    return b'MMGCPKG\0' + struct.pack('<2I', 1, len(blocks)) + directory + payload


def encode_terrain(ground):
    if set(ground) != {'origin', 'cell_size', 'columns', 'rows', 'heights_cm'}:
        raise ValueError('unknown terrain field')
    columns, rows = ground['columns'], ground['rows']
    if (type(columns) is not int or type(rows) is not int or
            not 2 <= columns <= BLOCK // 8 or rows < 2 or columns * rows > LIMIT // 8):
        raise ValueError('terrain dimensions exceed budget')
    if len(ground['heights_cm']) != rows:
        raise ValueError('terrain row count')
    coordinates = [*ground['origin'], ground['cell_size']]
    if len(coordinates) != 3 or not all(math.isfinite(v) for v in coordinates) or coordinates[2] <= 0:
        raise ValueError('invalid terrain coordinates')
    output = bytearray(b'TRN1' + struct.pack('<II3f', columns, rows,
                       *ground['origin'], ground['cell_size']))
    for row in ground['heights_cm']:
        if len(row) != columns:
            raise ValueError('terrain column count')
        data = bytearray()
        for delta in row:
            if type(delta) is not int or not -(1 << 63) <= delta < (1 << 63):
                raise ValueError('terrain delta outside signed 64-bit range')
            value = (delta << 1) ^ (delta >> 63)
            while value >= 128:
                data.append((value & 127) | 128)
                value >>= 7
            data.append(value)
        if len(data) > BLOCK:
            raise ValueError('terrain row exceeds block budget')
        output.extend(struct.pack('<I', len(data)))
        output.extend(data)
    return bytes(output)


def decode_terrain(data):
    if len(data) < 24 or data[:4] != b'TRN1':
        raise ValueError('terrain version/header')
    columns, rows, x, z, cell = struct.unpack_from('<II3f', data, 4)
    if (not 2 <= columns <= BLOCK // 8 or rows < 2 or
            columns * rows > LIMIT // 8 or rows > (len(data) - 24) // 6 or
            not all(math.isfinite(v) for v in (x, z, cell)) or cell <= 0):
        raise ValueError('terrain dimensions/coordinates')
    heights, at = [], 24
    for _ in range(rows):
        if len(data) - at < 4:
            raise ValueError('terrain truncated row length')
        size, = struct.unpack_from('<I', data, at)
        at += 4
        if size > BLOCK or size > len(data) - at or columns > size:
            raise ValueError('terrain invalid row length')
        end, row = at + size, []
        for _ in range(columns):
            value = 0
            for shift in range(0, 70, 7):
                if at >= end:
                    raise ValueError('terrain truncated varint')
                part = data[at]
                at += 1
                if shift == 63 and part > 1:
                    raise ValueError('terrain varint overflow')
                value |= (part & 127) << shift
                if not part & 128:
                    if shift and part == 0:
                        raise ValueError('terrain noncanonical varint')
                    break
            row.append((value >> 1) ^ -(value & 1))
        if at != end:
            raise ValueError('terrain trailing row bytes')
        heights.append(row)
    if at != len(data):
        raise ValueError('terrain trailing bytes')
    return dict(origin=[x, z], cell_size=cell, columns=columns, rows=rows, heights_cm=heights)


def read_json(path):
    return json.loads(path.read_text(encoding='utf-8'))


def local_file(folder, reference):
    path = (folder / reference).resolve()
    if not path.is_relative_to(folder.resolve()):
        raise ValueError('course reference escapes its folder')
    return path


def weather_seed(identity):
    value = 2166136261
    for byte in identity.encode('utf-8'):
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


def sky_projection(projection):
    # Whole-degree sky position is the mandated anonymity change. Local metres
    # and terrain remain untouched. Python round uses nearest, ties to even.
    values = [projection[key] for key in ('origin_lat', 'origin_lon')]
    if any(not isinstance(value, (int, float)) or isinstance(value, bool) or not math.isfinite(value)
           for value in values) or abs(values[0]) > 90 or abs(values[1]) > 180:
        raise ValueError('invalid sky coordinates')
    return dict(zip(('origin_lat', 'origin_lon'), map(round, values)))


def fixture_backdrop():
    # Tiny code-drawn BMP for GL-free authored fixtures which have no artwork.
    pixels = bytes([128, 128, 128, 128, 128, 128, 0, 0]) * 2
    return b'BM' + struct.pack('<IHHI', 54 + len(pixels), 0, 0, 54) + struct.pack(
        '<IiiHHIIiiII', 40, 2, 2, 1, 24, 0, len(pixels), 0, 0, 0, 0) + pixels


def compile_snapshot(folder, core_digest, allow_missing_backdrops=False):
    if len(core_digest) != 64 or any(c not in '0123456789abcdef' for c in core_digest):
        raise ValueError('core dependency must be a lowercase SHA-256')
    course = read_json(folder / 'course.json')
    # Existing invented display names supply neutral package identities.
    safe_id = '_'.join(course['name'].lower().split())
    if not safe_id or any(c not in 'abcdefghijklmnopqrstuvwxyz0123456789_' for c in safe_id):
        raise ValueError('display name needs an explicit safe identity')
    source_world = read_json(local_file(folder, course['world']))
    world = public(source_world)
    world['projection'] = sky_projection(source_world['projection'])
    holes = [public(read_json(local_file(folder, ref if '/' in ref or '.' in ref
                                        else 'holes/' + ref + '.json')))
             for ref in course['holes']]
    world = neutral_ids(world, course['id'], safe_id)
    holes = neutral_ids(holes, course['id'], safe_id)
    world['id'] = safe_id
    profile = {k: course[k] for k in PROFILE_KEYS if k in course}
    profile['weather_seed'] = course.get('weather_seed', weather_seed(course['id']))
    profile['provenance'] = 'retained_authored_defaults'
    profile['render_assets'] = {}
    for kind in ('sky', 'land'):
        image = local_file(folder, course['backdrop'][kind])
        data = image.read_bytes() if image.is_file() else (fixture_backdrop() if allow_missing_backdrops else None)
        if data is None or len(data) > BLOCK:
            raise ValueError(f'missing or oversized code-drawn backdrop: {image}')
        profile['render_assets'][kind] = dict(format='bmp', bytes=len(data), sha256=digest(data), hex=data.hex())
    # Assignments remain explicit, indexed by unchanged instance order.
    vegetation = {}
    assignments = {}
    for owner, document in [('world', world)] + [(f'hole/{i}', h) for i, h in enumerate(holes)]:
        for kind in ('trees', 'bushes'):
            if kind in document:
                instances = document.pop(kind)
                key = owner + '/' + kind
                assignments[key] = [instance.pop('species', None) for instance in instances]
                vegetation[key] = instances
    profile['species_assignments'] = assignments
    terrain = world.pop('ground')
    geometry = {'world': world, 'holes': holes}
    metadata = public({k: v for k, v in course.items() if k not in PROFILE_KEYS})
    metadata['id'] = safe_id
    sections = {2: canonical(geometry), 3: encode_terrain(terrain),
                4: canonical(vegetation), 5: canonical(profile),
                6: canonical({'sources': ['OpenStreetMap contributors (ODbL)',
                    'Klimadatastyrelsen Danish Elevation Model (CC BY 4.0)',
                    'AWS Terrain Tiles and their sources']})}
    sections[1] = canonical({'schema': 'retained-snapshot-2', 'course': metadata,
                            'geometry_sha256': digest(sections[2] + sections[3] + sections[4]),
                            'profile_sha256': digest(sections[5]),
                            'simulation_dependency_sha256': core_digest})
    return safe_id, sections


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--courses', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--core-sha256', required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    catalog = []
    for manifest in sorted(args.courses.glob('*/course.json')):
        safe_id, sections = compile_snapshot(manifest.parent, args.core_sha256)
        data = encode(sections)
        revision = digest(data)
        (args.output / (revision + '.course')).write_bytes(data)
        catalog.append({'id': safe_id, 'revision': revision, 'bytes': len(data),
                        'decoded_bytes': sum(map(len, sections.values()))})
    if len({c['id'] for c in catalog}) != len(catalog):
        raise ValueError('duplicate neutral course identity')
    (args.output / 'catalog.json').write_bytes(canonical(catalog))
    print(json.dumps(catalog, indent=2))


if __name__ == '__main__':
    main()
