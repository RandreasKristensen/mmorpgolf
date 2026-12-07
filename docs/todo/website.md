# The website: mmorpgolf.com

Build plan for the first website. Keep this until the site is live, then move
operating instructions beside the website source and remove this plan.
Read [content rules](../content_rules.md) and the website, privacy and data
licensing requirements in [launch todo](launch_todo.md) before implementation.

## Scope and decisions

Owner direction: two main pages, the current game main-menu look, the exported
MMORPGOLF logo and the latest screenshots used in the README. Keep the site
simple, with ordinary HTML and CSS; TypeScript only where interaction needs it.
The domain is `mmorpgolf.com`, bought at GoDaddy. This task plans the site;
it does not implement or publish it.

Recommendations below are the proposed implementation brief. Hosting, repository,
release destination and final visual details still need settling before launch.
Do not repeat the former broad design questionnaire: review concrete desktop and
phone mockups with the owner before building the full site.

## Pages and behaviour

### Home: `/`

- A compact shared header: a home link labelled MMORPGOLF and navigation for
  Home and Downloads. On the home page the large hero logo is the main branding.
- First screen: the game's logo on its grass hill, the current menu's sky/grass
  composition and button style, a short description and a Download button linking
  to `/downloads/`. Use the current menu as the reference, not a generic TV frame.
- A short HTML introduction explaining what the game is and its alpha status.
  The page must communicate the game in text as well as screenshots.
- Screenshot section: lead with `docs/imgs/14_tracer.png`, followed by the README's
  `12_night.png`, `13_sunrise.png`, `15_signs.png`, `16_map.png` and
  `17_rain_on_water.png`. Recheck README at implementation time for newer images.
  Preserve aspect ratios; clicking an image can open the full image directly.
- A final Download link and the shared footer. No carousel, autoplay or sound.
- Suggested tagline and descriptive copy are AI-written drafts for owner review;
  no public copy is approved by this plan.

### Downloads: `/downloads/`

- Same header, navigation and footer; a smaller logo leaves room for the files.
- Show the latest published alpha's version and release date, followed by explicit
  Windows, macOS and Linux downloads for packages that actually exist.
- Each download identifies its platform/architecture, file type and size. Include
  short installation instructions and only verified system requirements.
- Link release notes and older releases at the download provider. Explain actual
  online access requirements; distinguish installing the game from test access.
- Use ordinary direct download links. No account or platform detection is needed
  on the website. Do not describe the alpha as a free trial until that build exists.
- Initially update the version, details and links together when publishing a
  release. No browser-side GitHub API dependency. If manual updates become a
  burden, generate the same static HTML during release publication.
- Never show unavailable platform buttons or links to draft/private releases.

### Footer information

Keep two main pages for now. Include compact credits/data attribution and an
accurate privacy notice as sections on the home page, linked from both footers
as `/#credits` and `/#privacy`. Preserve required source and licence links and
provide the course-data download when required by the launch plan. If these
sections grow, move them to `/credits/` and `/privacy/`, updating all links.
A contact address and actual hosting data handling remain to be established.

## Navigation and room to grow

- Use normal HTML `<a>` links and a semantic `<nav>`, not a JavaScript router.
  Both pages work with scripts disabled, direct entry, refresh and browser Back.
- Use canonical paths `/` and `/downloads/`; normalize `/downloads` to that one
  path. Internal navigation always uses the canonical path.
- Mark the current page with `aria-current="page"` and a visible selected style.
  Keep Home and Downloads visible on phones; two links need no hamburger menu.
- Keep navigation in document flow. Use a shared content width and enough spacing
  for touch targets, visible keyboard focus and readable text.
- Add future sections as real pages, for example `/news/`, `/guide/` or `/faq/`.
  Add navigation only when a page exists; no empty placeholders or dropdowns now.
- Related game content belongs under this domain's paths. An independent service
  can use a subdomain later without changing these pages. Other projects can
  have their own sites; this plan does not create a multi-site platform.
- Share one stylesheet and asset directory. With two pages, keep the short header
  and footer HTML consistent by hand. If repeated pages become tedious, introduce
  build-time templates that still output ordinary HTML; do not fetch navigation
  with JavaScript or add an app framework solely for shared headers.

## Files and SEO

Proposed source layout (source repository/location still undecided):

```text
index.html
downloads/index.html
style.css
assets/
404.html
robots.txt
sitemap.xml
```

- Recommended: static HTML/CSS, no runtime framework or server. No dependencies
  are introduced by this plan. TypeScript, if later needed, compiles to JavaScript.
- Next.js can produce indexable static pages, but adds no necessary SEO capability
  for these two pages. Reconsider tooling for real authoring/application needs.
- Every page ships its meaningful text and links in the initial HTML. Give each
  a descriptive, unique title, meta description, one main heading and logical
  subheadings. Use MMORPGOLF consistently in public branding.
- Add canonical URLs on `https://mmorpgolf.com`, social share metadata with the
  game's own image, descriptive image alt text and explicit image dimensions.
  Size/compress screenshot variants; lazy-load below-fold images, not the hero.
- Include the canonical public pages in `sitemap.xml` and reference it from
  `robots.txt`. Configure one HTTPS hostname, redirect `www` and other aliases,
  return a genuine 404 for missing pages and avoid a single-page-app fallback.
- Verify the live domain with Google Search Console, submit the sitemap and inspect
  both URLs. Indexing/ranking is not guaranteed by a framework or this checklist.
- SEO references: [Google JavaScript SEO](https://developers.google.com/search/docs/crawling-indexing/javascript/javascript-seo-basics)
  and [Next.js static exports](https://nextjs.org/docs/app/guides/static-exports).

## Assets and presentation

- Export the game's logo with `py -3 tooling/art/export_logo.py`; use
  `build/branding/mmorpgolf-logo-4x.png` as the transparent source. See
  [tooling instructions](../../tooling/README.md). Copy approved exports into the
  site's assets; the deployed site must not depend on the game's build folder.
- Use only the game's own screenshots and code-drawn artwork. No stock or AI images.
  Review screenshots for trademarked course names before publishing.
- Sample palette and button styling from the current main menu. Resolve exact
  type, spacing and colours in the mockup; confirm any font's licence.
- Prefer still backgrounds, pixel headings and readable body text. Keep tape
  effects subtle if used and respect reduced motion. Do not apply a CRT distortion
  to text or reproduce the game's entire render pipeline in the browser.
- On phones, stack screenshots, scale the full logo, keep text readable and retain
  visible navigation. No fixed-size desktop canvas or horizontal scrolling.

## Hosting and releases (proposed)

- Cloudflare Pages for static hosting/HTTPS; GoDaddy remains the domain registrar.
  Start with Direct Upload, then add repository deployment if useful. Direct Upload
  and Git integration have different project setup paths; choose before creating
  the project. Verify current limits and terms before committing to the host.
- Host installers on public GitHub Releases, preferably in a separate downloads
  repository so making the game's source private does not break player downloads.
  Confirm this destination before wiring release tooling; no credentials in HTML.
- Free static hosting/download tiers are the intended starting point; domain
  renewals remain paid. Forms, payments and email are separate future decisions.
- Preview on `pages.dev` first. Add the domain to Cloudflare, preserve existing DNS
  and mail records, change nameservers at GoDaddy, then associate both hostnames
  in Pages and configure the redirect. Use account-supplied records, never guessed
  addresses. Verify HTTPS and links after DNS activation.
- [Direct Upload](https://developers.cloudflare.com/pages/get-started/direct-upload/),
  [custom domains](https://developers.cloudflare.com/pages/configuration/custom-domains/),
  [Pages limits](https://developers.cloudflare.com/pages/platform/limits/) and
  [GoDaddy nameservers](https://www.godaddy.com/help/change-my-domain-nameservers-664).

## Build and launch checklist

- [ ] Review desktop and phone mockups, including both pages and navigation.
- [ ] Confirm source location, hosting/deployment method, public release location,
  available builds, contact details and reviewed public text.
- [ ] Build static pages, asset exports, metadata, sitemap, robots and real 404.
- [ ] Verify keyboard navigation, focus, contrast, reduced motion, phone layout,
  image sizes, direct page loads and operation without JavaScript.
- [ ] Check every local asset/link, version and public download on a signed-out
  browser; verify attribution, privacy facts and required data download.
- [ ] Deploy preview, connect DNS/domain, check redirects, HTTPS and live URLs.
- [ ] Submit sitemap in Search Console and document website/release updates beside
  its source. Remove this plan once the site is live.

## Later scope

The launch checklist still calls for a trial, test-access form, store link when
there is a confirmed Steam app id, and eventual sales. Add these when supported
by real builds/services. No forms, mailing list, analytics, accounts, payment flow,
trailer or devlog in this first version. Keep privacy information in step with any
later data collection. Do not add Steam integration before owner authorization.
