"""Generate the window/installer icon: a small 1989 TV showing the menu's golf ball.

Build mmorpgolf-icon first, then run this script. The native tool draws the
picture with the menu's renderer; Pillow plays it on tape (colour, blur,
scanlines), draws the TV around it and packages the BMP and ICO. --website also
copies the ICO as the site's tab icon. --check compares without writing.
"""
import argparse
from io import BytesIO
from pathlib import Path
import subprocess
import tempfile

from PIL import Image, ImageDraw, ImageEnhance, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
SIZES = (16, 24, 32, 48, 64, 128, 256)
BEZEL = (62, 56, 50, 255)
BEZEL_INNER = (38, 34, 30, 255)
LIGHT = (235, 45, 35, 255)
LIGHT_RIM = (90, 20, 18, 255)
LIGHT_SHINE = (255, 170, 150, 255)
LIGHT_ACROSS = 0.8  # the standby light's centre, as a share of the width


def tape(picture):
    """The camcorder look at 256 pixels: stronger colour, soft focus, scanlines."""
    big = picture.resize((256, 256), Image.Resampling.NEAREST)
    big = ImageEnhance.Contrast(ImageEnhance.Color(big).enhance(1.25)).enhance(1.08)
    out = Image.blend(big, big.filter(ImageFilter.GaussianBlur(1.1)), 0.45)
    pixels = out.load()
    for y in range(0, 256, 3):
        for x in range(256):
            r, g, b = pixels[x, y]
            pixels[x, y] = (int(r * 0.84), int(g * 0.84), int(b * 0.84))
    return out


def television(screen, size):
    """The TV filling the square, its screen showing `screen`, its light under the right."""
    f = size / 256
    image = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    draw.rounded_rectangle((0, 0, size - 1, size - 1), radius=round(40 * f), fill=BEZEL)
    edge = round(5 * f)
    draw.rounded_rectangle((edge, edge, size - 1 - edge, size - 1 - edge), radius=round(34 * f), fill=BEZEL_INNER)
    side, bottom = round(20 * f), round(40 * f)
    width, height = size - 2 * side, size - bottom - side
    mask = Image.new("L", (width, height), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, width - 1, height - 1), radius=max(1, round(24 * f)), fill=255)
    image.paste(screen.resize((width, height), Image.Resampling.LANCZOS), (side, side), mask)
    x, y = size * LIGHT_ACROSS, size - (bottom + edge) / 2 - 0.5
    if size < 64:
        # A lamp drawn this small turns into a plus sign: one crisp square instead.
        n = max(1, size // 16)
        left, top = int(x - n / 2), int(y - n / 2 + 0.5)
        draw.rectangle((left, top, left + n - 1, top + n - 1), fill=LIGHT)
        return image
    r, rim = 6 * f, 8 * f
    draw.ellipse((x - rim, y - rim, x + rim, y + rim), fill=LIGHT_RIM)
    draw.ellipse((x - r, y - r, x + r, y + r), fill=LIGHT)
    draw.ellipse((x - r * 0.5, y - r * 0.6, x, y - r * 0.1), fill=LIGHT_SHINE)
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=ROOT / "build/test/mmorpgolf-icon.exe")
    parser.add_argument("--out", type=Path, default=ROOT / "assets/interface/icons")
    parser.add_argument("--website", type=Path, help="also write mmorpgolf-icon.ico into this folder")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    scratch = ROOT / "build/scratch"
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="icon-", dir=scratch) as directory:
        subprocess.run([str(args.exe.resolve()), directory], cwd=ROOT, check=True)
        screens = {}
        for grid in (64, 32):
            with Image.open(Path(directory) / f"screen_{grid}.bmp") as picture:
                screens[grid] = tape(picture.convert("RGB"))
    images = [television(screens[64 if size >= 64 else 32], size) for size in SIZES]
    bmp = BytesIO()
    images[-1].save(bmp, format="BMP")
    ico = BytesIO()
    images[-1].save(ico, format="ICO", sizes=[(size, size) for size in SIZES], append_images=images[:-1])
    outputs = {args.out / "mmorpgolf-icon.bmp": bmp.getvalue(), args.out / "mmorpgolf-icon.ico": ico.getvalue()}
    if args.website:
        outputs[args.website / "mmorpgolf-icon.ico"] = ico.getvalue()
    for target, data in outputs.items():
        if args.check:
            if not target.is_file() or target.read_bytes() != data:
                raise SystemExit(f"differs: {target}")
        else:
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
            print(target)


if __name__ == "__main__":
    main()
