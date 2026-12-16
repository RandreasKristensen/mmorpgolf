"""Seed installed packages using the owner SDK uploader and an existing CLI login.

No interactive login is initiated. Tokens are passed in a temporary file, never
as command arguments or output, and removed after the uploader exits.
"""
import argparse
from pathlib import Path
import re
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--server', required=True)
    parser.add_argument('--database', required=True)
    parser.add_argument('--packages', type=Path, required=True)
    parser.add_argument('--uploader', type=Path, required=True)
    parser.add_argument('--token-file', type=Path)
    args = parser.parse_args()
    command = [str(args.uploader.resolve()), args.server, args.database, str(args.packages.resolve())]
    if args.token_file:
        subprocess.run(command + [str(args.token_file.resolve())], check=True)
        return
    result = subprocess.run(['spacetime', 'login', 'show', '--token'], capture_output=True, text=True)
    matches = re.findall(r'(?<![A-Za-z0-9_-])eyJ[A-Za-z0-9_-]+\.[A-Za-z0-9_-]+\.[A-Za-z0-9_-]+', result.stdout)
    if result.returncode or len(matches) != 1:
        raise SystemExit('No existing CLI owner token. Sign in with spacetime login, or supply --token-file.')
    with tempfile.TemporaryDirectory(prefix='mmorpgolf-course-owner-') as directory:
        token = Path(directory) / 'owner.token'
        token.write_text(matches[0], encoding='utf-8')
        subprocess.run(command + [str(token)], check=True)


if __name__ == '__main__':
    main()
