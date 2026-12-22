# Anonymous course data in every release

Make the client, server and a public course-data download satisfy the
anonymity policy in [content rules](../content_rules.md). Also offer the
anonymous derivative database under ODbL 4.6(a) (owner decision 2026-12-02,
option A in the
[legal research](../course_layout_legal_research.md#publishing-anonymous-course-data-under-the-odbl)).
This is release work. It does not wait for the
[global course imports](global_course_pipeline.md), and it does not do that
plan's unrelated work.

Already built: `tooling/course_package/compile_snapshots.py` strips `source`,
`projection`, `osm_ref` and `osm_id`, rounds the sky origin to whole degrees and
gives courses their invented ids. The client and server read courses only from
those packages (`load_runtime_courses`, `load_course_package`, uploads through
`upload.tsv`). The server module embeds no course JSON. The identity lookup is
gitignored in `tooling/osm_import/.local/`.

## Release staging

- [ ] Stop shipping the authoring sources. `install(DIRECTORY assets ...)`
  (`CMakeLists.txt`, Windows, Linux and the macOS bundle) copies
  `assets/world/courses/`, which holds `osm_ref`, exact `origin_lat`/`origin_lon`
  and `tee_latlon`/`pin_latlon`, into every client zip and installer. Exclude
  that folder. Drop the catalog's `world`/`holes` paths into it
  (`install_runtime.py`) unless something at runtime still reads them. The
  source folders stay in the repo as importer, editor and test input.
- [ ] Stage only the packages the catalog names. `assets/world/course_packages/`
  keeps every revision ever built (198 files for 18 courses), and all of them
  ship today. Old revisions still in use by a draining server come from the
  server's upload, not the client install.
- [ ] Add a test that loads and starts every shipped course from a staged
  install tree that has no `world/courses/`, and checks each course's geometry
  digest against its source build.

## Public package contents

- [ ] Replace the `PRIVATE_KEYS` denylist with an allowlist of the keys the
  package readers use. Audit every string that reaches a section: hole or
  feature names, OSM tags, URLs, descriptions, operator/brand and debug labels.
  Anything readers do not need is dropped, and anything they do need is
  invented, not derived from the real club or town. Check that sun, weather and
  sky placement still work from the whole-degree origin.
- [ ] Make section 6 (sources) truthful for each course. It currently lists "AWS
  Terrain Tiles" for every course, while every shipped course is Danish and the
  credits name the DHM and GeoDanmark orthophoto instead. Write the importer's
  actual sources into the local provenance, and compile each package's notice
  from them. Name no course, area or source tile. Credit canopy data only once
  a course actually uses it.
- [ ] Put the ODbL 1.0 URI and "(C) OpenStreetMap contributors" in each package's
  notice section, and in a licence file beside the packages (ODbL 4.2).

## Course data download

- [ ] Add `tooling/course_package/export_data.py`. It decodes the staged
  `.course` files (not the source JSON) into a versioned
  `mmorpgolf-course-data-<version>.zip` of plain JSON in local metres. The zip
  holds each course's geometry, generated features (cart paths, tee pads, cups),
  terrain heights, vegetation and hand edits. Decoding the shipped packages is
  what guarantees the download matches the game. No binary package, private
  key, identity, source raster, tile id or credential goes in.
- [ ] Include a README with reuse terms, the ODbL 1.0 text or URI, the OSM
  attribution and the copyright page link. Identify the terrain as its own
  section under the elevation model's licence (CC BY 4.0, data owner, dataset
  link, a modification notice). Heights shaped by OSM features (green lifts,
  bunker and water carving) are covered by the ODbL. Vegetation read from the
  orthophoto and DHM/Overflade carries those sources' notices.
- [ ] Build the archive and its SHA-256 in `tooling/release/build_release.ps1`,
  `build_release.sh` and `.github/workflows/release.yml`, next to the client and
  server zips.

## Licences and credits

- [ ] Fix `LICENSE` and `tooling/release/third_party_header.txt`. Both still
  name the removed paths `assets/holes`, `assets/courses` and
  `assets/course_worlds`. Point them at the shipped packages and the data
  download. Say plainly that the proprietary game licence does not restrict
  reuse of the separately licensed course data.
- [ ] Add a course-data page to the existing licences menu (`menu.licences.*`).
  It names OpenStreetMap, the ODbL and https://www.openstreetmap.org/copyright,
  credits the elevation and orthophoto sources with their licences, and gives
  the data download's address. Keep `menu.main.credits` until that page ships.
  Ship `THIRD_PARTY.txt` and the package licence file with both the client and
  the server zip.
- [ ] Update [content rules](../content_rules.md) with where credits and the
  download live. Update the [launch checklist](launch_todo.md) items for
  attribution and the credits screen.

## Hosting

- [ ] Host the archive free, with no account or purchase, from the same public
  release source as the game downloads: `release.json` in `mmorpgolf-website/`,
  with the matching version, size and checksum. The data page in the website's
  credits links to it. Cloudflare Pages caps files at 25 MiB, so the archive
  probably lives with the game packages. The owner still has to confirm that
  release source. Keep the archive for every version that was distributed.

## Release checks

- [ ] Add `tooling/release/check_anonymity.py`, run by every release script. It
  scans the staged client tree, the installer and zips, the server zip and
  module wasm, decoded `.course` payloads and the data archive for:
  - names and aliases from `.local/course_identity.json`, matched
    case-insensitively after folding diacritics;
  - OSM element ids (`way/`, `node/`, `relation/`, and W/N/R-prefixed numbers);
  - latitude/longitude pairs finer than whole degrees, and `source`/`projection`
    keys outside the allowed sky origin;
  - the lookup file, provenance files, `world/courses/` and orphan packages.

  The check fails the release when it finds any of these, and also when the
  lookup is missing. It must never print the names it finds. It also confirms
  that the archive's JSON matches the staged packages and that the licence
  file, `THIRD_PARTY.txt` and the credits link are present.
- [ ] Run the import verification, the course and package tests, the
  client/server compatibility checks and a full release build. Confirm every
  course loads with its intended geometry. Verify the hosted download, signed
  out, before distributing the matching game release.
- [ ] Owner: back up `tooling/osm_import/.local/` (identity lookup and
  provenance) outside the repo.

Done when a release's client, server and data download carry no real names,
OSM ids or fine coordinates, and a recipient can download and reuse the
complete offered course database for that version without access to the repo.
Repository history, earlier releases and matching geometry can still identify
courses. This work does not establish rights in the depicted layouts.
