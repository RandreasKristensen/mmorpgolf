# Public course data download

Publish the source-licensed course data alongside the public game download,
including after GitHub becomes private. Implements the existing owner decision
to offer the anonymous derivative database under ODbL 4.6(a); see
[legal research](../course_layout_legal_research.md#publishing-anonymous-course-data-under-the-odbl)
and [global course imports, section 13](global_course_pipeline.md).

- [ ] Generate a versioned archive of every shipped course as plain JSON in
  local metres, from the exact content staged for that release. Include geometry,
  generated gameplay features, vegetation and hand edits; a binary package or
  importer instructions alone are not the chosen offer.
- [ ] Apply [course anonymisation](3_course_anonymisation.md) to the archive and
  notices. Exclude the private identity lookup, precise coordinates, OSM IDs,
  source rasters and credentials. Retain required source attribution.
- [ ] Include OpenStreetMap contributor attribution, the ODbL 1.0 URI and clear
  reuse terms with the derivative database. Identify independent elevation/data
  sections under their actual source licences, with attribution, dataset links
  and modification notices. Include canopy-derived vegetation and its notices
  when that source is actually used; do not credit planned sources as shipped.
- [ ] Correct obsolete course paths in `LICENSE` and
  `tooling/release/third_party_header.txt`. Ensure the proprietary game licence
  does not purport to restrict reuse of separately licensed data.
- [ ] Host the archive free of charge on the release website, without an account
  or purchase requirement. Show the matching game/content version and checksum;
  retain the corresponding downloads for previously distributed versions.
- [ ] Link the data download and its licence from the game's Credits and licences
  screen and the website's download/data-credits page. Ship `THIRD_PARTY.txt`
  and applicable package notices with both client and server distributions.
- [ ] Make release staging verify that the archive matches shipped course data,
  notices and credits links exist, and no private source/identity data is present.
  Verify the hosted download before distributing the matching game release.

Done when a recipient can obtain and reuse the complete offered course database
for the distributed version independently of access to the game repository.
This does not require publishing proprietary game code or art, and does not
resolve separate rights in depicted course layouts.
