"""Exercise SDK ingestion against an already published disposable local database.

No module publication, credential acquisition or database deletion is performed.
The caller supplies the owner token file; it is never printed.
"""
import argparse
import json
from pathlib import Path
import subprocess
import time

from compile_snapshots import canonical, compile_snapshot, digest, encode
from install_runtime import core_dependency


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--server', required=True)
    parser.add_argument('--database', required=True)
    parser.add_argument('--token', type=Path, required=True)
    parser.add_argument('--uploader', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--assets', type=Path, required=True)
    args = parser.parse_args()
    if not args.server.startswith(('http://127.0.0.1:', 'http://localhost:')):
        parser.error('this check uses a disposable local host')
    if not args.database.startswith('mmorpgolf-course-check-'):
        parser.error('database name must start with mmorpgolf-course-check-')
    args.output.mkdir(parents=True, exist_ok=True)
    dependency = core_dependency(args.assets)
    identity, sections = compile_snapshot(args.assets / 'world/courses/cold_york', dependency)
    cases = []

    def sql(query):
        result = subprocess.run(['spacetime', 'sql', '--server', args.server, '--format', 'json',
                                 args.database, query], capture_output=True, text=True, check=True)
        return json.loads(result.stdout)[0]['rows']

    def current():
        rows = sql(f"SELECT revision FROM course_catalog WHERE course_id = '{identity}'")
        return rows[0][0] if rows else ''

    def package(name, content=None, revision=None, core=None):
        data = encode(content or sections)
        sha = revision or digest(data)
        folder = args.output / name
        folder.mkdir(exist_ok=True)
        (folder / f'{sha}.course').write_bytes(data)
        chunks = ','.join(digest(data[at:at + 65536]) for at in range(0, len(data), 65536))
        (folder / 'upload.tsv').write_text('\t'.join((identity, sha, core or dependency,
                                         str(len(data)), chunks)) + '\n', encoding='utf-8')
        return folder, sha

    def upload(folder, *options, succeeds=True, token=None, refusal=None):
        result = subprocess.run([str(args.uploader.resolve()), args.server, args.database, str(folder.resolve()),
                                 str(args.token.resolve()) if token is None else token, *options],
                                capture_output=True, text=True, timeout=180)
        if (result.returncode == 0) != succeeds:
            raise AssertionError(f'upload outcome differs: {options}: {result.stdout} {result.stderr}')
        if refusal and refusal not in result.stderr:
            raise AssertionError(f"expected refusal {refusal}: {result.stderr}")
        return result.stdout.strip()

    def check(name, run):
        before = current()
        run()
        if current() != before:
            raise AssertionError(f'{name} changed the live catalog')
        cases.append(name)
        print(f'PASS {name}', flush=True)

    baseline, revision = package('baseline')
    if current():
        raise AssertionError('check requires an empty course catalog')
    check('partial upload stays private', lambda: upload(baseline, '--chunk-limit', '17'))
    check('missing chunk cannot seal', lambda: upload(baseline, '--seal-only', succeeds=False))
    check('equal duplicate chunk succeeds', lambda: upload(baseline, '--chunk-limit', '1'))
    # Same immutable key, changed bytes and a matching new per-chunk digest.
    changed = bytearray((baseline / f'{revision}.course').read_bytes())
    changed[-1] ^= 1
    duplicate = args.output / 'duplicate'
    duplicate.mkdir(exist_ok=True)
    (duplicate / f'{revision}.course').write_bytes(changed)
    hashes = ','.join(digest(changed[at:at + 65536]) for at in range(0, len(changed), 65536))
    (duplicate / 'upload.tsv').write_text('\t'.join((identity, revision, dependency, str(len(changed)), hashes)) + '\n')
    # Alter the first, already-uploaded chunk rather than merely a missing chunk.
    changed[400] ^= 1
    (duplicate / f'{revision}.course').write_bytes(changed)
    fields = (duplicate / 'upload.tsv').read_text().strip().split('\t')
    fields[4] = ','.join(digest(changed[at:at + 65536]) for at in range(0, len(changed), 65536))
    (duplicate / 'upload.tsv').write_text('\t'.join(fields) + '\n')
    check('differing duplicate is refused', lambda: upload(duplicate, '--chunk-limit', '1', succeeds=False))
    wrong_hash, _ = package('wrong-whole-hash', revision='f' * 64)
    check('whole package hash must match', lambda: upload(wrong_hash, succeeds=False))
    wrong_core, _ = package('wrong-core', core='0' * 64)
    check('incompatible core is refused', lambda: upload(wrong_core, succeeds=False))
    check('unauthorized upload is refused', lambda: upload(baseline, '--chunk-limit', '1', token='-', succeeds=False, refusal="owner_only"))
    print(upload(baseline, '--verify-transfer'), flush=True)
    if current() != revision:
        raise AssertionError('resumed upload did not activate')
    cases.append('resume, seal, activate and scoped byte-exact download')
    print('PASS ' + cases[-1], flush=True)
    check('stale activation intent is refused', lambda: upload(baseline, '--activate-only', '--expected', 'f' * 64, succeeds=False))
    print(upload(baseline, '--verify-transfer'), flush=True)
    cases.append('unchanged package skips ingestion and verifies download')
    check('active revision cannot be collected', lambda: upload(baseline, '--cleanup', succeeds=False))
    print(upload(baseline, '--maintenance-start'), flush=True)
    # Distinct authored profiles over exactly the retained geometry.
    def replacement(label, temperature):
        content = dict(sections)
        profile = json.loads(content[5])
        profile['air']['mean_temperature_c'] = temperature
        content[5] = canonical(profile)
        manifest = json.loads(content[1])
        manifest['profile_sha256'] = digest(content[5])
        content[1] = canonical(manifest)
        return package(label, content)

    pending_b, revision_b = replacement('pending-b', 20.25)
    pending_c, revision_c = replacement('pending-c', 21.25)
    check('maintenance holds validated activation pending', lambda: upload(pending_b))
    check('latest validated pending intent replaces its predecessor', lambda: upload(pending_c))
    check('stale pending intent is refused', lambda: upload(pending_b, '--activate-only',
          '--expected', revision, '--expected-pending', revision_b, succeeds=False))
    check('pending revision cannot be collected', lambda: upload(pending_c, '--cleanup', succeeds=False))
    print(upload(baseline, '--maintenance-step'), flush=True)
    print(upload(baseline, '--maintenance-finish'), flush=True)
    until = time.monotonic() + 30
    while current() != revision_c and time.monotonic() < until:
        time.sleep(0.1)
    if current() != revision_c:
        raise AssertionError('latest pending revision did not activate after maintenance')
    until = time.monotonic() + 30
    while time.monotonic() < until:
        old = sql(f"SELECT retired FROM course_world WHERE revision = '{revision}'")
        if old and old[0][0]:
            break
        time.sleep(0.1)
    else:
        raise AssertionError('unreferenced draining world did not retire')
    print(upload(baseline, '--cleanup'), flush=True)
    if sql(f"SELECT revision FROM course_revision WHERE revision = '{revision}'"):
        raise AssertionError('bounded revision cleanup left its stage')
    if not sql(f"SELECT world_id FROM course_world WHERE revision = '{revision}'"):
        raise AssertionError('retirement lost its nonreusable world tombstone')
    cases.append('maintenance opens latest pending, scheduled retirement and bounded collection')
    print('PASS ' + cases[-1], flush=True)
    result = dict(cases=cases, revision=revision, encoded_bytes=(baseline / f'{revision}.course').stat().st_size,
                  chunk_bytes=65536, dependency=dependency, server=args.server, database=args.database)
    (args.output / 'results.json').write_text(json.dumps(result, indent=2) + '\n')
    print(f'{len(cases)} host checks passed')


if __name__ == '__main__':
    main()
