# Browser tools

Three static pages, published to GitHub Pages on every push to `main`
([pages.yml](../.github/workflows/pages.yml)). They need Chrome or Edge, because
only those browsers have Web Serial. One hosted copy serves every school: a
dongle talks to whichever stack its credential belongs to.

| Page | For | Hosted |
|------|-----|--------|
| `browse.html` | Students: the text browser | https://kevinl95.github.io/ButterFi/browse.html |
| `provision.html` | Setting up dongles, one or a batch | https://kevinl95.github.io/ButterFi/provision.html |
| `index.html` | Debugging: raw protocol console | https://kevinl95.github.io/ButterFi/index.html |

## Local development

Web Serial treats `localhost` as secure, so a plain static server works:

```bash
python3 -m http.server 4173 --directory web
# http://localhost:4173/browse.html
```

Tests: `node --test tests/web/*.test.mjs`.

## Code

- `protocol.js`: the USB frame layer and `ButterfiDevice` (connect, query,
  chunk assembly, resend). Shared by `browse.html` and `index.html`. The
  protocol is in [docs/shared-protocol.md](../docs/shared-protocol.md).
- `browse.js`: the student page. It drives the transfer (asks for missing
  chunks, resumes after a dropped link, gives up on a dead page), decodes the
  Brotli/gzip/plain payload, and keeps history in memory only.
- `butterfi-markup.js`: renders the scraper's text format (`#` headings, `-`
  lists, `>N[text]` links with a `>N url` table at the end).
- `provision.html`: self-contained page that writes the UF2 to the bootloader
  drive and the credential over USB. It reads AWS `certificate.json` directly.
- `sw.js`: caches the pages for offline launch. It serves cached files first,
  so **bump `CACHE_NAME` whenever you change any file under `web/`**, or
  installed copies keep the old one.
- `vendor/brotli-decode.js`: Google's Brotli decoder (see
  [vendor/README.md](./vendor/README.md)).
