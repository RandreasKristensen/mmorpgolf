"""Export the game's logo as transparent PNGs, using its C++ drawing code.

Run from any directory: py -3 tooling/art/export_logo.py
Requires a configured test build and Pillow (already used by art/import tooling).
"""
import argparse
import ctypes
from pathlib import Path
import subprocess
import sys
import tempfile

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=ROOT / "build/branding")
    args = parser.parse_args()
    output = args.out.resolve()
    output.mkdir(parents=True, exist_ok=True)
    if sys.platform == "win32":
        ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(), 0x40)
    subprocess.run(["cmake", "--build", str(ROOT / "build/test"), "--target", "mmorpgolf-logo"], cwd=ROOT, check=True)
    executable = ROOT / "build/test" / ("mmorpgolf-logo.exe" if sys.platform == "win32" else "mmorpgolf-logo")
    scratch = ROOT / "build/scratch"
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="logo-", dir=scratch) as temporary:
        folder = Path(temporary)
        subprocess.run([str(executable), str(ROOT / "assets"), str(folder)], cwd=ROOT, check=True)
        # The overlay is opaque artwork. Painting on black and white gives an
        # exact coverage mask without confusing its dark outline with background.
        with Image.open(folder / "logo_black.bmp") as source:
            black = source.convert("RGB")
        with Image.open(folder / "logo_white.bmp") as source:
            white = source.convert("RGB")
        alpha = ImageChops.invert(ImageChops.difference(white, black).getchannel("R"))
        if {value for _, value in alpha.getcolors()} != {0, 255}:
            raise SystemExit("Logo contains partial opacity; export needs straight-alpha recovery")
        logo = black.convert("RGBA")
        logo.putalpha(alpha)
        bounds = alpha.getbbox()
        if bounds is None:
            raise SystemExit("Logo renderer produced no artwork")
        bottom = int((folder / "grass_bottom.txt").read_text())
        logo = logo.crop((0, max(0, bounds[1] - 3), logo.width, bottom))
        logo.save(output / "mmorpgolf-logo.png")
        logo.resize((logo.width * 4, logo.height * 4), Image.Resampling.NEAREST).save(output / "mmorpgolf-logo-4x.png")
        for name in ("menu", "loading"):
            with Image.open(folder / f"{name}.bmp") as source:
                source.resize((source.width * 2, source.height * 2), Image.Resampling.NEAREST).save(output / f"{name}.png")
    print(f"Website logo: {output / 'mmorpgolf-logo-4x.png'}")


if __name__ == "__main__":
    main()
