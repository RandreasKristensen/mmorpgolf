"""Photograph scene specs with the release build and write the website's WebP files.

py -3 tooling/scene_photos/shoot.py [spec.json ...] [--site ../mmorpgolf-website]

Without specs, every website_*.json here. Each spec runs once per date
(MMORPGOLF_PHOTOS, docs/performance.md) into build/scene_photos/; that date's
pictures are written to <site>/assets/<website_folder>/ (the spec's key, read
only here) as <view>-<date>-<weather>-<hhmm>.webp, or <view>-<setup steps>.webp
for a spec with setup dials (one date, weather and hour), at most 1600 pixels
wide at quality 85 as the website's screenshots are, and the BMPs deleted, so
a large grid never fills the disk. Pictures already written are kept: a
stopped run picks up at the first date it lacks.
"""
import argparse
import json
import os
import subprocess
import sys
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
WIDTH = 1600


def hour_name(hour):
    minutes = round(hour * 60) % (24 * 60)
    return f'{minutes // 60:02d}{minutes % 60:02d}'


def setup_names(spec):
    names = ['']
    for dial in spec.get('setup_dials', []):
        names = [f'{name}-{step["name"]}' for name in names for step in dial['steps']]
    return names


def website_name(spec, view, stem):
    # <date>-<weather>-<hhmm>[-<step>...] as the game names it.
    return f'{view}-{"-".join(stem.split("-")[3:])}' if spec.get('setup_dials') else f'{view}-{stem}'


def shoot_date(spec, date, exe, window, scene):
    names = [website_name(spec, view['name'], f'{date["name"]}-{weather["name"]}-{hour_name(hour)}{setup}')
             for view in spec['views'] for weather in spec['weathers'] for hour in spec['hours'] for setup in setup_names(spec)]
    if all((scene / (name + '.webp')).is_file() for name in names):
        print(f'{spec["course"]} {date["name"]}: already written')
        return
    work = ROOT / 'build' / 'scene_photos' / f'{spec["course"]}-{date["name"]}'
    work.mkdir(parents=True, exist_ok=True)
    one_date = dict(spec, dates=[date])
    spec_path = work / 'spec.json'
    spec_path.write_text(json.dumps(one_date), encoding='utf-8')
    env = dict(os.environ, MMORPGOLF_COURSE=spec['course'], MMORPGOLF_GAME_TIME=f'{date["date"]}T{spec["hours"][0]}',
               MMORPGOLF_WINDOW=window, MMORPGOLF_PHOTOS=str(spec_path), MMORPGOLF_PHOTOS_OUT=str(work))
    if subprocess.run([str(exe)], env=env, cwd=ROOT).returncode != 0:
        sys.exit(f'The photo run for {spec["course"]} {date["name"]} failed; see its log.')
    for view in spec['views']:
        for bmp in sorted((work / view['name']).glob('*.bmp')):
            picture = Image.open(bmp).convert('RGB')
            scale = min(1.0, WIDTH / picture.width)
            picture = picture.resize((round(picture.width * scale), round(picture.height * scale)), Image.LANCZOS)
            picture.save(scene / (website_name(spec, view['name'], bmp.stem) + '.webp'), quality=85)
            bmp.unlink()
    print(f'{spec["course"]} {date["name"]}: {len(names)} pictures')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('specs', nargs='*')
    parser.add_argument('--site', default=str(ROOT / 'mmorpgolf-website'))
    parser.add_argument('--window', default='1920x816')
    args = parser.parse_args()
    specs = [Path(spec).resolve() for spec in args.specs] or sorted(HERE.glob('website_*.json'))
    exe = ROOT / 'build' / 'release' / ('mmorpgolf.exe' if os.name == 'nt' else 'mmorpgolf')
    for spec_path in specs:
        spec = json.loads(spec_path.read_text(encoding='utf-8'))
        scene = Path(args.site) / 'assets' / spec['website_folder']
        scene.mkdir(parents=True, exist_ok=True)
        for date in spec['dates']:
            shoot_date(spec, date, exe, args.window, scene)


if __name__ == '__main__':
    main()
