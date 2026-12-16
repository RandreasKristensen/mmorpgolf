# Course anonymisation before public download

Finish the existing neutral-branding policy for every shipped course. This is
release work; it does not depend on completing the global importer or moving
courses into server tables. Coordinate with [course tables](1_course_tables.md)
and [global course imports](global_course_pipeline.md), without doing their
unrelated work.

- [ ] Remove real names, aliases, branded URLs, source element IDs and fine
  georeferencing from public content. Existing imports include `osm_ref`,
  `origin_lat`, `origin_lon`, `tee_latlon` and `pin_latlon`. Keep runtime geometry
  in local metres and only the coarse location needed for simulation (whole
  degrees under the content rules). Inspect what readers need before removing
  fields; do not break sun/weather placement.
- [ ] Preserve identities, exact origins and acquisition/source records in the
  gitignored `tooling/osm_import/.local/course_identity.json` and local provenance
  files, backed up outside the repo. Do not lose or falsify provenance.
- [ ] Keep all mandatory source credits and licences truthful and visible.
  Coordinate the [course data download](4_course_data_download.md) so it uses the
  same anonymous data as the game.
- [ ] Add release checks against the local identity lookup for real names and
  aliases, forbidden source/location fields and accidental lookup inclusion.
  Inspect staged client assets, server module data, archives, decoded compressed
  payloads and distributed reports/debug strings. Check the actual release
  artifacts, not just source JSON.
- [ ] Run applicable content/import, client/server compatibility and release
  checks; confirm every course still loads and uses its intended geometry.

Done when the public client, server and data downloads satisfy the anonymity
policy. Earlier public history and matching geometry can still identify courses;
this work does not establish course-layout rights. See the
[legal research](../course_layout_legal_research.md).
