# Privacy

What the official server and website keep about people, why, and how the owner
answers a request. The public notice is `mmorpgolf-website/privacy/index.html`
(https://mmorpgolf.com/privacy/, opened by PRIVACY in the game). **Change the
notice, this file and `tooling/privacy/tables.json` together with the behaviour
they describe.** Written with AI help, not reviewed by a lawyer.

Data controller: Andreas Rand Kristensen, Denmark. Contact: support@mmorpgolf.com.
Whoever runs another server is the controller there, with their own notice
(`privacy_url` in `assets/play/online.json`).

## What is kept

`tooling/privacy/tables.json` lists every server table: whose rows they are, why
they exist, and who sees them (`everyone`, `nearby` players, the `player`, the
`operator`). A test fails when a table is missing there. A Public table is
readable by any client whatever the game subscribes to, so nothing private goes in one.

| Data | Purpose | Basis (GDPR art. 6) | Kept |
|---|---|---|---|
| Account, linked logins, progress, history | Playing online | 1(b) contract | Until the player has it deleted |
| Presence, ball, bag, cart, booking | Playing together | 1(b) | While in play |
| Link and support codes | What the player asked for | 1(b) | `link_code_minutes`, `support_code_hours` |
| Link code counts and outcomes | Against guessing codes | 1(f) security | `link_record_keep_hours` |
| `tee_start`: how late rounds start | Judging the tee times | 1(f) running the service | `tee_start_keep_days` |
| XP awards | One event pays once | 1(b) | `xp_award_keep_hours`, then monthly sums |
| Mail, request register | Answering people | 1(c), 1(f) | A year after the last message or answer |
| Deletion register | Repeating deletions after a restore | 1(c) | 35 days |
| Website requests, at Cloudflare | Delivery and security | 1(f) | Cloudflare: "a limited period" |

The times are the `server` section of `assets/play/tuning/network.json`;
`delete_old_records` applies them. The public player table holds no sign-in times.
The server stores no email address or real name. No analytics.

**Lapsed accounts.** A named account is never deleted for being unused (owner
decision). Assessment: coming back to one's golfer is what a player expects of a
persistent game, the data is a pseudonym and golf scores, and deletion is one mail
away. The cost is keeping people who never return, so reconsider if
accounts ever hold more than that. Guests and unnamed accounts go with their session.

## Who else handles it

Checked 2026-12-30.

| Provider | Handles | Known | Not published |
|---|---|---|---|
| Clockwork Laboratories, Inc. (US): Maincloud, SpacetimeAuth | The database; the sign-in, with its email address and perhaps name and picture; IP addresses | Services run from the US ([terms](https://spacetimedb.com/terms-of-service)); backups by plan: Free none, Pro 7 days, Team 30 | Data processing agreement, transfer safeguard, hosting country, subprocessors, how long IP addresses and sign-ins are kept |
| Cloudflare, Inc. (US): website | IP address, page, browser; network error reports | [Processing agreement](https://www.cloudflare.com/cloudflare-customer-dpa/) with Data Privacy Framework and standard clauses; [subprocessors](https://www.cloudflare.com/gdpr/subprocessors/); also its own controller for network data | Exact log retention |

**Open: Clockwork Labs' agreement (GDPR articles 28 and 44-46).** An EU
operator needs both a processing agreement and a transfer safeguard with its host.
Ask contact@clockworklabs.io, then put the answer here and in the notice:

> I run a game from Denmark on SpacetimeDB Maincloud with SpacetimeAuth, and my
> players are in the EU. Please send me: (1) your data processing agreement
> (GDPR article 28); (2) the safeguard for transfers to the US (standard
> contractual clauses or Data Privacy Framework); (3) the country Maincloud and
> SpacetimeAuth store data in, and whether I can choose the EU; (4) your
> subprocessors; (5) how long you keep IP addresses, connection logs, sign-in
> records and backups; (6) whether deleting a user in the SpacetimeAuth
> dashboard erases them everywhere, and when.

If there is no such agreement, the alternatives are hosting SpacetimeDB on an EU
machine (`server/hosting.md`) with another OpenID Connect provider, or legal advice.

The sign-in asks for the `profile` scope. The server uses only the login's issuer
and subject, so try dropping it (`auth_scopes`) the next time sign-in is tested live.

## Answering a request

Answer within **one month** of receiving it; free of charge. Difficult requests
may take two months more if the person is told why within the first month.

1. `py -3 tooling/privacy/privacy.py received access` (or `correction`, `deletion`)
   notes it; `requests` lists what is due. Look every week.
2. **Whose account is it?** Ask for a support code (SETTINGS, ACCOUNT, SUPPORT CODE)
   and run `find --code <code>`. A golfer's name proves nothing. Someone who cannot
   get into the game writes from their sign-in email: find that user in the
   SpacetimeAuth dashboard and match its login; if it cannot be matched, say so and
   do not guess. **Never ask for a password, token or identity papers.**
3. Do it:
   - *Access or portability*: `export <account>` writes a readable JSON file, which
     serves both. Look it over, add what SpacetimeAuth's dashboard shows about the
     user, send it to the address that asked, delete the file. The notice covers the rest
     of what article 15 asks for.
   - *Correction*: `rename <account> <name>`. The rest is the player's to change in the
     game, or a true record of play.
   - *Deletion*: `delete <account>`. It ends a live session, deletes every row and
     checks that none is left. Then delete the user in SpacetimeAuth's dashboard (Users)
     and any export. Ask the player to SIGN OUT: a game still signed in would make a
     new, empty account.
   - *Restriction or objection*: decide by hand; the short-lived records above are the only
     ones resting on legitimate interest.
4. Answer, saying what was done, and `close <number>`.

What stays after a deletion: the mail and the registers for the times above, and
backups until they expire. XP or scores that other players earned beside the deleted
one are theirs.

**After restoring a backup**, before letting players in: `reapply`
(`--deleted-on <name>` if the database had another name then).

## Access and logs

- Only the owner publishes, reads private tables and holds the provider accounts; use
  two-factor sign-in on Clockwork Labs, Cloudflare, GitHub, the domain and the mailbox.
- The owner's `spacetime login` token opens the whole database. It stays in the CLI's
  own files on the owner's PC: never in the repo, a chat or a screenshot.
- Never select or export `server_config`: it holds the server secret.
- Nothing prints tokens, codes, names or login ids. The module logs a refused
  login's issuer and audience only. Keep it so.
- `~/mmorpgolf-privacy/` (registers and exports) is on the owner's PC only: keep it
  out of shared or synced folders.

## If something leaks

1. **Stop it**: take the database's games offline or publish a fix. Replace what was
   exposed: `spacetime logout` and login, `admin_set_config` with a new secret, the
   Cloudflare token.
2. **Write down** when it was found, what happened, whose data, how many people and what
   was done. Every breach is recorded, reported or not.
3. **Assess within 72 hours** of finding it. Unless a risk to people is unlikely, report it to
   Datatilsynet within those 72 hours through [virk.dk](https://virk.dk); an incomplete
   report on time beats a complete one late.
4. **Tell the players** without delay if the risk to them is high, such as sign-in emails tied to
   golfers. The server has no addresses: use SpacetimeAuth's users, the website and the
   game's news channels.
