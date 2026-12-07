# SEO: getting mmorpgolf.com found

The site (`mmorpgolf-website/`) is live at mmorpgolf.com but Google does not
list it yet (2026-12-07). The brand word "mmorpgolf" has almost no competition,
so the site should rank first for it once indexed. Generic searches ("online
golf", "multiplayer golf", "mmo golf", "golf rpg") are held by big games and
stores; reach those through listings on sites that already rank, not the site.

## Do now

- [ ] Google Search Console: add `mmorpgolf.com` as a Domain property, verify
  with a DNS TXT record, submit `https://mmorpgolf.com/sitemap.xml` and request
  indexing of `/` and `/downloads/`.
- [ ] Bing Webmaster Tools: import from Search Console (also covers DuckDuckGo).
- [ ] Real text on the home page, owner-written (AI drafts must be flagged):
  - a descriptive `<title>`, e.g. `MMORPGOLF – online multiplayer golf RPG on real courses`;
  - a one- or two-sentence meta description and matching `og:description`;
  - a short intro paragraph using the phrases people search naturally
    (online golf game, multiplayer golf, golf RPG, MMO golf), including
    "MMORPG golf" as two words beside MMORPGOLF. No keyword stuffing.
- [ ] A JSON-LD `VideoGame` block in the home page head (name, genre,
  platforms, screenshot, url). It is a data block, so the CSP's
  `script-src 'none'` does not affect it.

## Do over time

- [ ] itch.io and IndieDB pages linking to mmorpgolf.com.
- [ ] YouTube: link the site in every description; upload more gameplay clips
  with descriptive titles.
- [ ] Reddit posts with screenshots and a link (r/indiegaming, r/golf,
  r/IndieDev, r/playmygame).
- [ ] A social account under the same name (Twitter/Bluesky/TikTok) linking the site.
- [ ] Steam page, once the owner confirms a Steam app id (blocked until then).
- [ ] More real pages as content exists (`/guide/`, `/news/`, a page per
  course), each able to rank for its own searches. Describe courses; no
  trademarked course names.
- [ ] Skip paid SEO tools, SEO services and bought links.
