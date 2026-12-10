# Shared cart radio from matching local files

## Agreed scope

Players can listen along to another player's cart radio when they have an
identical music file locally. Match exact file bytes by hash; metadata edits,
different encodings and different releases do not match. No fingerprinting,
metadata matching, music uploads or audio streaming between players.

The server coordinates playback and records listeners. Each client reads and
plays its own file. Keep the existing solo/offline radio complete.

## Entry points and rules

Read `../networking_rules.md`, `../rendering_rules.md` (sound),
`../content_rules.md` and `../development.md` before implementation. Use
`../code_map.md` to confirm entry points:

- `src/game/radio_playlist.h`: local playlist rules.
- `src/audio/radio_feed.h`: background file work.
- `src/audio/radio_stream.h`: mixer playback and seeking.
- `src/core/app_radio.cpp`, `src/core/cart_radio.h`: cart controls and display.
- Existing room/cart rows, client bridge and snapshot reconciliation for the
  online integration; follow their current ownership and authority rules.

## Implementation

- [ ] Index supported songs in the existing music folder off the frame/audio
  threads. Use a collision-resistant whole-file hash (SHA-256); check existing
  approved dependencies before choosing an implementation, and flag any new
  dependency before adding it. Cache hashes locally, invalidate changed files,
  handle removal/read failure, and avoid using stale hashes if a file changes
  during indexing or playback preparation.
- [ ] Publish only the selected track's hash and playback state. Never publish
  folder paths, folder inventories or file contents. Match requests against the
  local index; report a match only when the file is available for playback.
- [ ] Add server-owned radio session and listener state tied to the cart/source.
  Include controller identity, track hash, playing/paused state, playback
  position anchored to a server timestamp, and a revision. Validate control
  rights and input bounds; adopt complete authoritative snapshots and reject
  stale revisions. Bump protocol version and regenerate bindings together.
- [ ] Let a player join/leave listening and register that membership on the
  server. Resolve the exact interaction and controller handoff policy before
  implementing UI. A missing match is a normal unavailable-track state; never
  substitute another song. On each track change, resolve the new hash and
  update listener availability.
- [ ] Start a matching local file at the position calculated from the shared
  timeline and estimated server time. Send immediate state updates for track
  changes, pause/resume and seeks, plus periodic timing updates. Measure local
  playback position, tolerate small drift and correct larger drift without
  repeated audible jumps. Pick cadence, tolerance and correction strategy after
  measuring the existing decoder's seek accuracy; account for loading delay,
  latency, end-of-track and late joins.
- [ ] Preserve the cart's existing spatial sound, volume and underwater mix.
  Define cleanup for leave, disconnect, controller departure, cart removal and
  room changes; reconnect from the current complete snapshot. Keep internal
  synchronization timestamps out of player-facing UI: only the in-game clock
  is shown.

## Verification

- [ ] Fixtures: identical bytes match across filenames; edited tags or audio do
  not match; duplicate files, changed/deleted files and failed reads behave
  predictably without blocking the frame.
- [ ] Pure timeline/reconciliation tests: delayed updates, clock offset, late
  join, pause/resume, forward/back seek, track change, stale revisions and
  reconnect; verify drift corrections against measured playback positions.
- [ ] Server/bridge tests: validated control rights, listener registration and
  cleanup, complete snapshot adoption and bounded malformed inputs.
- [ ] Two-client playtest with identical files: join mid-song, seek, pause,
  resume and change tracks. Repeat with a missing file and a modified copy;
  verify neither plays the wrong song. Check spatial audio and solo/offline.
- [ ] Run applicable checks through `tooling/check.ps1`, one at a time. Record
  the resulting behavior in affected system docs and remove this plan when built.
