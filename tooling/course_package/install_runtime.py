"""Install retained packages and neutral backdrop paths for native runtime builds."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
from compile_snapshots import canonical, compile_snapshot, digest, encode, read_json, weather_seed

CORE_FOLDERS = ('play/tuning', 'play/progression', 'play/items', 'play/effects',
                'interface/fonts', 'world/props', 'world/hub')


def core_dependency(assets):
    framed = bytearray()
    files = sorted(path for folder in CORE_FOLDERS for path in (assets / folder).rglob('*.json'))
    for path in files:
        for data in (path.relative_to(assets).as_posix().encode(), path.read_bytes()):
            data = data.replace(b'\r\n', b'\n')
            framed.extend(struct.pack('<Q', len(data)))
            framed.extend(data)
    return hashlib.sha256(framed).hexdigest()


def install(assets, allow_missing_backdrops=False):
    output = assets / 'world/course_packages'
    output.mkdir(parents=True, exist_ok=True)
    dependency = core_dependency(assets)
    catalog = []
    upload_index = []
    for manifest in sorted((assets / 'world/courses').glob('*/course.json')):
        safe_id, sections = compile_snapshot(manifest.parent, dependency, allow_missing_backdrops=allow_missing_backdrops)
        data = encode(sections)
        revision = digest(data)
        destination = output / (revision + '.course')
        if not destination.is_file() or digest(destination.read_bytes()) != revision:
            temporary = output / (revision + '.course.tmp')
            temporary.write_bytes(data)
            temporary.replace(destination)
        course = read_json(manifest)
        course['weather_seed'] = course.get('weather_seed', weather_seed(course['id']))
        course['id'] = safe_id
        folder = manifest.parent.relative_to(assets).as_posix()
        course['world'] = folder + '/' + course['world']
        course['holes'] = [folder + '/' + (ref if '/' in ref or '.' in ref else 'holes/' + ref + '.json') for ref in course['holes']]
        for key in ('sky', 'land'):
            source = (manifest.parent / course['backdrop'][key]).resolve()
            if not source.is_relative_to(manifest.parent.resolve()):
                raise ValueError('backdrop escapes course folder')
            destination = output / safe_id / (key + '.bmp')
            destination.parent.mkdir(parents=True, exist_ok=True)
            if source.is_file():
                shutil.copyfile(source, destination)
            elif not allow_missing_backdrops:
                raise ValueError(f"missing backdrop {source}")
            else:
                destination.write_bytes(bytes.fromhex(json.loads(sections[5])["render_assets"][key]["hex"]))
            course['backdrop'][key] = destination.relative_to(assets).as_posix()
        catalog.append(dict(course=course, revision=revision, simulation_dependency=dependency, profile_digest=digest(sections[5])))
        chunk_hashes = ','.join(digest(data[offset:offset + 65536]) for offset in range(0, len(data), 65536))
        upload_index.append('\t'.join((safe_id, revision, dependency, str(len(data)), chunk_hashes)))
    if not catalog or len({entry['course']['id'] for entry in catalog}) != len(catalog):
        raise ValueError('missing or duplicate courses')
    temp = output / 'catalog.json.tmp'
    temp.write_bytes(canonical(catalog))
    temp.replace(output / 'catalog.json')
    upload_temp = output / 'upload.tsv.tmp'
    upload_temp.write_text('\n'.join(upload_index) + '\n', encoding='utf-8')
    upload_temp.replace(output / 'upload.tsv')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--assets', type=Path, required=True)
    parser.add_argument('--fixtures', type=Path)
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    if args.fixtures:
        if not args.output:
            parser.error('--fixtures requires --output')
        for folder in CORE_FOLDERS:
            shutil.copytree(args.assets / folder, args.output / folder, dirs_exist_ok=True)
        shutil.copytree(args.fixtures, args.output, dirs_exist_ok=True)
        install(args.output.resolve(), allow_missing_backdrops=True)
    else:
        install(args.assets.resolve())
