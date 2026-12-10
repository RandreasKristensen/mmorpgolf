"""Photograph a JSON prop with the native game renderer; Pillow only converts
the captured BMPs to PNG and arranges the four photographs for inspection.

cmake --build build/test --target mmorpgolf-preview-prop
python tooling/art/preview_prop/preview_prop.py hub_bus --out build/prop_preview/bus [--label TEXT]
The three 12 m views and 25 m view all retain the full camcorder/tape/TV path.
--close POINT (a model point name) adds close.png (0.9 m in front of it) and seat.png
(from a cart driver's eye) of that point. rear.png and board.png (3 m from its board, with the board text) are extra.
--club (a club model) photographs its head soled from the face, back and toe and head up in the bag.
--bag (the bag model) photographs it looked into as the game frames it, with each club's cursor zone drawn
over it (zones.png), and from its side.
"""
import argparse
import os
from pathlib import Path
import subprocess
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[3]
NAMES = ("side", "front", "three_quarter", "tape_25m", "rear", "board")


def draw_zones(output):
    """The bag view with each club's cursor zone tinted and outlined, its
    head marked and the highlighted (lifted) club's zone in amber."""
    rows, heads = [], []
    for line in (output / "zones.txt").read_text().splitlines():
        if line.startswith("head"):
            _, slot, x, y = line.split()
            heads.append((int(slot), float(x), float(y)))
        else:
            rows.append([int(v) for v in line.split()])
    with Image.open(output / "bag_view.png") as base:
        picture = base.convert("RGBA")
    w, h = picture.size
    cell_w, cell_h = w / len(rows[0]), h / len(rows)
    tint = Image.new("RGBA", picture.size, (0, 0, 0, 0))
    paint = ImageDraw.Draw(tint)
    palette = [(230, 90, 70), (90, 170, 230), (120, 210, 110), (230, 200, 80), (200, 120, 230), (90, 220, 200), (240, 150, 60)]
    for r, row in enumerate(rows):
        for c, club in enumerate(row):
            if club < 0:
                continue
            colour = (255, 190, 40) if club == 6 else palette[club % len(palette)]
            box = [c * cell_w, r * cell_h, (c + 1) * cell_w, (r + 1) * cell_h]
            paint.rectangle(box, fill=colour + (70,))
            edge = any(0 <= r + dr < len(rows) and 0 <= c + dc < len(row) and rows[r + dr][c + dc] != club
                       for dr, dc in ((0, 1), (1, 0), (0, -1), (-1, 0)))
            if edge:
                paint.rectangle(box, fill=(255, 255, 255, 200))
    for slot, x, y in heads:
        px, py = (x + 1) / 2 * w, (1 - y) / 2 * h
        paint.ellipse([px - 5, py - 5, px + 5, py + 5], fill=(255, 255, 255, 255))
    Image.alpha_composite(picture, tint).convert("RGB").save(output / "zones.png")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prop", help="Prop name or JSON path")
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--exe", type=Path, default=ROOT / "build/test/mmorpgolf-preview-prop.exe")
    parser.add_argument("--label", help="board text (default: the book's title, the longest course name)")
    parser.add_argument("--wrist", action="store_true", help="watch poses: right, left, observer, lowered, seated and night")
    parser.add_argument("--close", help="model point to photograph up close")
    parser.add_argument("--club", action="store_true", help="a club's head up close")
    parser.add_argument("--bag", action="store_true", help="the bag looked into, with its cursor zones")
    args = parser.parse_args()
    prop = Path(args.prop)
    if not prop.is_file():
        prop = ROOT / "assets/world/props" / (args.prop + ".json")
    output = args.out.resolve()
    output.mkdir(parents=True, exist_ok=True)
    names = NAMES + (("close", "seat") if args.close else ())
    env = dict(os.environ, **({"MMORPGOLF_PREVIEW_CLOSE": args.close} if args.close else {}))
    if args.wrist: env["MMORPGOLF_PREVIEW_WRIST"] = "1"
    if args.club: env["MMORPGOLF_PREVIEW_CLUB"] = "1"
    if args.bag: env["MMORPGOLF_PREVIEW_BAG"] = "1"
    subprocess.run([str(args.exe), str(prop.resolve()), str(output)] + ([args.label] if args.label else []),
                   cwd=ROOT, env=env, check=True)
    if args.club or args.bag:
        names = ("face", "back", "toe", "in_bag") if args.club else ("bag_view", "zones", "bag_side")
        for name in names:
            if name == "zones":
                continue
            with Image.open(output / (name + ".bmp")) as capture:
                capture.convert("RGB").save(output / (name + ".png"))
        if args.bag:
            draw_zones(output)
        sheet = Image.new("RGB", (800 * min(len(names), 2), 620 * ((len(names) + 1) // 2)), (30, 30, 30))
        labels = ImageDraw.Draw(sheet)
        for i, name in enumerate(names):
            with Image.open(output / (name + ".png")) as capture:
                sheet.paste(capture.resize((800, 600)), ((i % 2) * 800, (i // 2) * 620 + 20))
            labels.text(((i % 2) * 800 + 12, (i // 2) * 620 + 4), name, fill="white")
        sheet.save(output / "views.png")
        print(output / "views.png")
        return
    sheet = Image.new("RGB", (1600, 1240), (30, 30, 30))
    labels = ImageDraw.Draw(sheet)
    for i, name in enumerate(names):
        with Image.open(output / (name + ".bmp")) as capture:
            capture.convert("RGB").save(output / (name + ".png"))
            if i >= 4:
                continue
            sheet.paste(capture.resize((800, 600)), ((i % 2)*800, (i // 2)*620+20))
        caption = ("right-handed POV", "left-handed POV", "observer", "lowered")[i] if args.wrist else name
        labels.text(((i % 2)*800+12, (i // 2)*620+4), caption, fill="white")
    sheet.save(output / "views.png")
    print(output / "views.png")


if __name__ == "__main__":
    main()
