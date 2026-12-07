"""Generate the window/installer icon from the native menu logo renderer.

Build mmorpgolf-icon first, then run this script. Pillow only resizes the native
drawings and packages the BMP and ICO. --check compares without writing assets.
"""
import argparse
from io import BytesIO
from pathlib import Path
import subprocess
import tempfile

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=ROOT / "build/test/mmorpgolf-icon.exe")
    parser.add_argument("--out", type=Path, default=ROOT / "assets/interface/icons")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    scratch = ROOT / "build/scratch"
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="icon-", dir=scratch) as directory:
        subprocess.run([str(args.exe.resolve()), directory], cwd=ROOT, check=True)
        with Image.open(Path(directory) / "title.bmp") as picture:
            title = picture.convert("RGB")
        with Image.open(Path(directory) / "mark.bmp") as picture:
            mark = picture.convert("RGB")
        sizes = (16, 24, 32, 48, 64, 128, 256)
        images = [(mark if size <= 32 else title).resize((size, size), Image.Resampling.LANCZOS)
                  for size in sizes]
        bmp = BytesIO()
        title.save(bmp, format="BMP")
        ico = BytesIO()
        images[-1].save(ico, format="ICO", sizes=[(size, size) for size in sizes], append_images=images[:-1])
        outputs = {"mmorpgolf-icon.bmp": bmp.getvalue(), "mmorpgolf-icon.ico": ico.getvalue()}
        for name, data in outputs.items():
            target = args.out / name
            if args.check:
                if not target.is_file() or target.read_bytes() != data:
                    raise SystemExit(f"differs: {target}")
            else:
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(data)
                print(target)


if __name__ == "__main__":
    main()
