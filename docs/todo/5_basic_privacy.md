# Basic privacy arrangements before public online access

Make the public alpha's data handling understandable and give players a working
way to exercise their rights. Keep this proportional to the actual service;
manual support is acceptable initially. Public profile data and pseudonymous
account identifiers can still be personal data.

- [ ] Inventory actual collection, storage, visibility and recipients from the
  server schema, client login flow, website and deployed services. Include
  account/login mappings, profile and login timestamps, sessions, link codes,
  rate limits, gameplay/progress/history, logs and backups. Record which rows
  are public, caller-only or operator-only; a subscription filter is not an
  access-control guarantee.
- [ ] Verify what Maincloud, SpacetimeAuth and the website/download host process,
  including IP/access logs, authentication profile data, hosting regions,
  retention, subprocessors and any international transfers. Do not infer this
  from the game's tables. Confirm the applicable provider roles, agreements
  and transfer safeguards for the deployed configuration.
- [ ] Record the purpose and lawful basis for each category. Keep collection
  limited to operating accounts, online play and necessary security/support.
  Check whether public `player.created_at` and `player.last_login` are needed
  by other players; restrict them if they are not. Do not add analytics or
  optional collection merely to implement this plan.
- [ ] Set retention and deletion rules for transient sessions/link codes,
  security/rate-limit records, detailed gameplay events, hosting logs and
  backups. Preserve the owner decision that named lapsed accounts are kept
  frozen until the player deletes them; document and assess that retention
  separately from short-lived operational data. Guests and unfinished
  registrations retain their existing session-end cleanup.
- [ ] Publish a concise privacy notice identifying the operator and contact,
  data categories, purposes/bases, public visibility, providers/transfers,
  retention and player rights, including how to complain to Datatilsynet.
  Link it on the website and before online registration/sign-in; describe
  offline/local saves and OS-stored refresh credentials separately from
  server collection. Describe only verified handling.
- [ ] Establish a contact-based process for access, correction and deletion
  requests, with proportionate account-ownership verification and tracking
  against applicable response deadlines. Never request passwords or refresh
  tokens. Provide account data in a readable export and assess portability
  requests where applicable; an automated portal is not required initially.
- [ ] Implement and verify deletion for a named account across linked logins,
  active sessions, reservations/room state, progress, history and related
  records. Revoke access and prevent orphan rows or resurrection on reconnect.
  Cover provider-held data according to responsibility, and backups with an
  expiry/restore procedure that reapplies deletions. Explain any justified
  retention exceptions rather than promising immediate erasure everywhere.
- [ ] Review operator access, credentials and logs: no raw tokens or link codes
  in diagnostics, restricted production/backups access, and a practical
  incident-response process including assessment of notification duties.
- [ ] Test cross-account visibility and the access/export/deletion lifecycle,
  including linked identities, a live session and reconnect. Follow protocol
  and binding rules for schema/reducer changes. Verify notice links and the
  support contact against the deployed public build.

Done when the notice matches deployed behavior and a real player can request
their data or deletion and receive a verified result. Track commercial/Steam
publication in [the launch checklist](launch_todo.md); this plan covers the
website alpha first. Reference:
[Datatilsynet's notice guidance](https://www.datatilsynet.dk/regler-og-vejledning/gdpr-univers-for-smaa-virksomheder/trin-4-oplys-om-at-du-behandler-personoplysninger).
