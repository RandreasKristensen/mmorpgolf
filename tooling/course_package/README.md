# Course packages

Imported courses ship and travel as immutable packages. The scripted hub stays
embedded and generated; only imported courses use this path.

## Container format 1

`src/game/course_package.h` is the shared C++ codec for game, tools and the
module, independent of filesystem and database APIs. All integers are unsigned
little-endian 32-bit. The header is the magic `MMGCPKG\0`, version 1 and block
count, followed by a directory of 56-byte entries:

| Offset | Value |
|---|---|
| 0 | Section kind |
| 4 | Block index within section |
| 8 | Codec (1 = zlib stream) |
| 12 | Absolute payload offset |
| 16 | Compressed length |
| 20 | Decoded length |
| 24 | 32-byte SHA-256 of decoded bytes |

Section kinds are 1 manifest, 2 physical geometry, 3 terrain, 4 vegetation,
5 authored profile and 6 attribution; all are required. Entries sort by
(kind, index) with contiguous indices from zero; payloads follow in that order
with no gaps, overlap or trailing data, each one complete zlib stream.

A block decodes to 1 through 4 MiB, the package to at most 512 MiB, the
directory to at most 4096 blocks. Lengths are checked before inflating, and a
sentinel output byte detects understated decoded lengths. The revision is the
SHA-256 of the whole file; section digests never replace checking the revision
the server names.

Binary32 arrays keep exact loaded bits and reject non-finite values. Terrain
deltas are canonical signed-64 zigzag varints; overlong, overflowing, truncated
and trailing encodings are errors.

### Terrain section TRN1

ASCII `TRN1`, uint32 columns and rows, then binary32 origin X, origin Z and cell
size. Each row is a uint32 byte length and exactly `columns` varints: the first
is the absolute centimetre height, the rest deltas. The world loader performs
checked accumulation and the unchanged `float(centimetres) * 0.01f`.

## Retained snapshots

`compile_snapshots.py` converts the authored course JSON without acquisition.
Physical geometry and vegetation are round-trippable JSON; the profile keeps the
authored values, explicit per-instance species and the original `weather_seed`,
labelled `retained_authored_defaults`. Package identities are the neutral
invented names; source identity and projection fields are removed, except the
whole-degree `origin_lat`/`origin_lon` the sky needs (nearest, ties to even:
a deliberate solar-position change). The profile also carries the code-drawn
sky and land BMPs as bounded hex with byte count and SHA-256.

`course_snapshot.h` checks schema, core dependency and the geometry/profile
digests, then hands documents to the ordinary course, hole and world loaders;
decoding is neither sealing nor admission.

## Runtime

The main build runs `install_runtime.py`, writing ignored
`assets/world/course_packages/` with a catalog pinning each revision and the
core simulation dependency (sorted core JSON, CRLF-normalized, each framed by a
uint64 length; course JSON excluded). Startup and travel use
`load_runtime_courses`/`start_course` with no authoring-JSON fallback. Test
fixtures are packaged under the test build directory.

The module stores packages in private chunk tables (64 KiB chunks). Owner-only
reducers stage chunks, checkpoint the whole-package SHA-256 in 1 MiB steps,
inflate one block per step, then validate semantically before sealing.
Activation checks the current and pending deploy intent. Replaying an equal
chunk succeeds; different bytes never overwrite one. Clients request a booked
revision and receive at most sixteen chunks at a time through `my_course_chunks`,
verify the whole package, install it atomically under its revision, then
confirm admission to the booked world.

`course_revision_drain` allows one current and one draining world per course;
a further validated revision stays pending. A scheduled check retires a
draining world only when no reservation, member, flight or motion needs it.
Owner maintenance closes admissions and returns players to the hub under the
ordinary departure rules.

PicoSHA2 is vendored from upstream commit
`161cb3fc4170fa7a3eca9e582cebd27cc4d1fe29` with one narrow extension to save
and restore unfinished hash state between reducers; its notice and zlib's are
collected by `tooling/release/third_party.py`.

## Tools and checks

```powershell
# Standalone codec tests, native and under Emscripten/Node (after emsdk_env.ps1):
cmake -S tooling/course_package -B build/course_package/native -G Ninja
cmake --build build/course_package/native
build/course_package/native/course_package_check.exe
emcmake cmake -S tooling/course_package -B build/course_package/wasm -G Ninja
cmake --build build/course_package/wasm
node build/course_package/wasm/course_package_check.js
# Snapshot compiler tests:
python -m unittest discover -s tooling/course_package -p test_compile_snapshots.py
```

`tooling/check.ps1 "course package"` runs the native package tests.
`seed.py` uploads installed packages with the Rust SDK uploader
(`mmorpgolf-course-upload` in `net/client_bridge`) and an existing CLI owner
login; unchanged active packages are skipped. `check_host.py` exercises
interrupted, duplicate and refused uploads on a disposable local database.

`MMORPGOLF_TEST_TRACE=1` makes the test executable print each test's name and
wall milliseconds. Under Windows PowerShell 5, capture it with `Start-Process`
and separate stdout/stderr files: `*>` aborts on the first stderr line.

The three new `online.error.course_*` messages in `en.json` are AI-written
player-facing text for download, integrity and admission failures.
