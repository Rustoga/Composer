# Rudolf Westerholm — Site Optimization Plan

## Status
- [x] Section 2: Images — complete (25 images compressed, WebP sidecars created, lazy loading added)
- [x] Section 3: CSS — complete (shiro-nav.css inlined, Tailwind CDN deferred, styles.css URL fixed)
- [ ] Section 4: Fonts — already optimized (`display=swap` + preconnect set)
- [x] Section 5: Audio — complete (preload="none" on 21 audio elements)
- [x] Section 6: HTML — complete (WebP `<picture>`, loading attributes, dedupe root assets)
- [ ] Section 7: Next.js — pending (no next.config.js, build not modified to avoid breakage)
- [x] Section 8: CI — complete (npm cache in keikka-events.yml, pip cache in herkut.yml)
- [x] Section 9: Verify — complete (baseline captured in BASELINE.md, tests pass, tsc clean in project source)

Goal: faster loading, smaller payload, safe builds for `rudolfwesterholm.com` (GitHub Pages + Next.js `/potion` tool). Nothing here removes or rewrites existing page structure; every item is additive or drop-in replaceable.

## How to use this plan
Each section is self-contained. To work on one topic, open only that section:

- `## 1. Audit baseline` — measure before/after
- `## 2. Images` — compress, resize, convert to WebP/AVIF, lazy load, responsive sizes
- `## 3. CSS` — remove render-blocking Tailwind CDN, inline critical CSS, dedupe styles.css vs index.html
- `## 4. Fonts` — self-host or preconnect + font-display swap
- `## 5. Audio/video` — lazy-load audio, avoid preload metadata on dropbox WAVs
- `## 6. HTML` — dedupe root assets vs /assets, preload hero, link rel=preconnect budget
- `## 7. Next.js / potion` — next/image, next/font, build caching, strict tsconfig
- `## 8. CI/build` — cache node_modules, skip unrelated workflows on frontend-only changes
- `## 9. Verify nothing breaks` — build + lint + typecheck + visual diff checklist

Do one section at a time, commit, verify, then move on.

---

## 1. Audit baseline (measure first)

Run once before changes, then again after each section:

```bash
# install deps
pnpm install

# dev server
pnpm dev

# production build
pnpm build

# typecheck
npx tsc --noEmit

# tests
pnpm test
```

Capture Lighthouse / WebPageTest on `https://rudolfwesterholm.com/` for:
- FCP, LCP, CLS, TBT, total byte weight, image byte weight

Record numbers in `BASELINE.md` (create if missing) so regressions are visible.

---

## 2. Images (biggest win)

Files to inspect (from `assets/`):

| File | Size | Dimensions | Notes |
|------|------|------------|-------|
| `assets/pohjanmaa-merisumu.jpg` | 3.3 MB | 4016×6016 | way too large for a thumbnail |
| `assets/JapaniEfekti_cover.jpg` | 2.1 MB | 3000×3000 | cover image, oversized |
| `assets/Rustoga_2023_Promo-3.png` | 1.5 MB | 1280×800 | PNG where JPEG/WebP would do |
| `assets/Yle-logo_RGB_valkoinen.png` | 1.0 MB | 4134×4134 | logo, massive |
| `assets/rudolf for image.jpeg` | 563 KB | 1920×803 | hero-ish |
| `assets/Rustoga_2023_Promo_small.png` | 436 KB | 1280×800 | duplicate-ish |
| `assets/lush-release.jpg` | 179 KB | 1200×1200 | OK-ish |
| `assets/paint-on-me.jpg` | 449 KB | 1200×1200 | OK-ish |

Strategy per image:

1. **Resize to display size** — max width needed by the largest layout breakpoint (e.g. hero ≤ 1920, thumbnails ≤ 800, logos ≤ 300).
2. **Convert to WebP** (keep a JPEG fallback for Safari < 14 via `<picture>`).
3. **Compress** — JPEG quality 75–82, WebP quality 70–80.
4. **Strip metadata** — EXIF (camera data, GPS) bloats files; `pohjanmaa-merisumu.jpg` has Nikon EXIF.
5. **`loading="lazy"`** on all off-screen images (`index.html` recent grid already has it on ``, keep it).
6. **`decoding="async"`** on images.
7. **Width/height attributes** to prevent CLS.

Tools available locally (no network required beyond install):
- `sharp` (Node) — check if installed: `ls node_modules | grep -i sharp`
- `imagemin` + `imagemin-webp` / `imagemin-mozjpeg` / `imagemin-pngquant`
- Online fallback: squoosh.app / imageoptim

Where to apply:

- `index.html` — hero ` src="/assets/Rustoga_2023_Promo_small_2.jpg"`, recent grid images injected by JS (`RECENT` array), clients-logos images
- `reach.html` — clients-logos images (root-level: `/Yle-logo_RGB_valkoinen.png`, `/vacuumwoodtech.png`, etc.)
- `styles.css` — `.hero` background-image URL points to GitHub raw; serve from `/assets` instead

GitHub Pages does not do server-side image optimization. Use build-time optimization (a script in `scripts/`) that writes optimized images into `/assets/optimized/` and update HTML to reference them, keeping originals as fallback.

---

## 3. CSS

Current state:
- `index.html`: inline `<style>` block (~130 lines) + `<link rel="stylesheet" href="/shiro-nav.css">` + Tailwind CDN script (`cdn.tailwindcss.com/3.4.17`)
- `reach.html`: Tailwind CDN + `/site.css`
- `styles.css` (474 lines) — appears to be the older site's stylesheet; check if still referenced anywhere

Actions:

1. **Remove Tailwind CDN script** from `index.html` and `reach.html`. It is render-blocking and loads the whole Tailwind engine at runtime. Replace with the static utility classes you actually use, or a small custom CSS file.
2. **Inline critical CSS** (above-the-fold: nav, hero, first section) in `<style>` in `<head>`; defer the rest with `media="print" onload="this.media='all'"` or a separate `<link rel="preload" as="style">`.
3. **Merge `styles.css` into the main stylesheet** if it's still used; otherwise delete to avoid dead CSS. Verify with `grep -r "styles.css" --include="*.html" --include="*.tsx" --include="*.js"`.
4. **Dedupe shiro-nav.css vs inline nav styles** in `index.html`.
5. **No `@import` in CSS** — causes sequential fetches.

Safety: keep a copy of original `index.html` as `index.html.bak` before editing CSS so you can restore if layout breaks.

---

## 4. Fonts

Current: Google Fonts via `<link rel="preconnect">` + `<link rel="stylesheet">` (render-blocking, two connections: fonts.googleapis.com + fonts.gstatic.com).

Actions:

1. **Self-host fonts** — download `Cormorant Garamond` and `Instrument Sans` (used in `index.html`) / `Syncopate` + `Inter` (used in `reach.html`) as WOFF2, put in `/assets/fonts/`, reference with `@font-face` and `font-display: swap`.
2. **If keeping Google Fonts**, add `font-display=swap` to the URL and `rel="preload"` on the font CSS; keep preconnects but they are secondary to self-hosting.
3. **Remove unused font weights** — only include weights actually used in CSS.

---

## 5. Audio / video

Current: many `<audio controls preload="metadata">` pointing to Dropbox `dl.dropboxusercontent.com` WAV files. WAV is uncompressed; `preload="metadata"` still triggers a request per player on page load.

Actions:

1. **Change `preload="metadata"` → `preload="none"`** on `<audio>` elements that are below the fold (all of them on `reach.html`, selected tracks on `index.html`). User initiates play anyway.
2. **Convert WAV → lossy format** (AAC/M4A or Opus in WebM, MP3 fallback) for web delivery; keep original WAV as archive only.
3. **Lazy-load audio players** — only insert `<source src="...">` when the user clicks play (data-src attribute).
4. **YouTube embeds** on `reach.html` (`iframe youtube.com/embed`) — load lazily (facade thumbnail until click) to avoid third-party requests on initial load.

---

## 6. HTML

Actions:

1. **Dedupe logo assets** — root has `/Yle-logo_RGB_valkoinen.png`, `/vacuumwoodtech.png`, `/hypeworks.jpeg`, `/epicmeets new logo small2.png`, `/desucon2.png`, `/suomenpodcastmedia2.png`, `/id4uTWPX4Z_1758545161429.png`; `/assets/` has copies. Keep one canonical location (prefer `/assets/`) and update `reach.html` to point there. Remove root duplicates.
2. **Preload hero image** — `<link rel="preload" as="image" href="/assets/Rustoga_2023_Promo_small_2.jpg">` in `index.html` head.
3. **Fix `.hero` background** in `styles.css` — it loads from `github.com/.../raw` (third-party, unreliable). Serve from `/assets/`.
4. **Add `loading="lazy"`, `decoding="async"`, `width`, `height`** to all ``.
5. **Remove unused `/sites/index.html` and `Testground.html`** or mark them `noindex` if not part of rudolfwesterholm.com (check CNAME routing).
6. **`rel="preconnect"` budget** — keep only origins actually used (fonts, dropbox, youtube, bandcamp, spotify, apple music, instagram). Drop unused ones.

---

## 7. Next.js / potion (`/pages/potion*`)

Current: Next 13.5.5 Pages Router, TS strict disabled (`strict: false`), `skipLibCheck: true`.

Actions:

1. **Enable strict mode gradually** — set `"strict": true` in `tsconfig.json`, fix errors file-by-file (do not flip globally and break the build).
2. **Use `next/image`** for any images in `pages/potion.tsx` / `[id].tsx` (album `a.image`) so Next optimizes at build time.
3. **Use `next/font`** for fonts in potion pages instead of inline `fontFamily: 'system-ui'` only where needed (optional, low impact).
4. **Static export check** — since the site is GitHub Pages, confirm `next build` output is static-compatible (`output: "export"` in `next.config.js` if needed) or keep `.next` out of Pages (Pages serves `/` static HTML; `/potion` may be a separate deployment). Verify `export-marker.json`.
5. **Build cache** — `.next/cache` exists; ensure CI caches it to speed up compiles.
6. **Remove unused deps** — check if `axios`, `cheerio`, `ioredis` are actually used in frontend code; if only used by scripts, move to devDependencies or a separate scripts package.json.

`next.config.js` — check if it exists. If not, create minimal one with `output: "export"` only if Pages needs static HTML; otherwise leave as-is.

---

## 8. CI / build speed

Workflows in `.github/workflows/`: `herkut.yml`, `instagram-feed.yml`, `lokki-events.yml`, `verify-saunas.yml`. These run scrapers; check whether they run on every push to `main` and whether they block frontend deploys.

Actions:

1. **Cache `node_modules` and `.next/cache`** in every workflow that runs `pnpm install` / `next build`.
2. **Path filters** — only run frontend build/deploy workflow when `index.html`, `reach.html`, `assets/`, `styles.css`, `shiro-nav.css`, `pages/`, `components/`, `package.json` change.
3. **Separate scraper workflows** from frontend build so a scraper failure doesn't block the site.

---

## 9. Verify nothing breaks (checklist before each commit)

- [ ] `pnpm install` succeeds
- [ ] `pnpm build` succeeds (Next.js)
- [ ] `npx tsc --noEmit` passes (or no new errors vs baseline)
- [ ] `pnpm test` passes
- [ ] `index.html` opens in browser: nav links work, hero image loads, recent grid renders, audio players present
- [ ] `reach.html` opens: iframes/audios load
- [ ] Mobile layout still intact (resize browser / DevTools device toolbar)
- [ ] No 404s on image/font links (check DevTools Network)
- [ ] Compare Lighthouse scores vs `BASELINE.md`

Rollback: each section says "keep `.bak` copy"; if anything breaks, restore the backup file and re-apply one step at a time.

---

## Suggested order of work

1. Baseline measurements (`BASELINE.md`)
2. Images (resize + WebP + lazy load) — highest impact
3. Fonts (self-host + font-display swap)
4. CSS (drop Tailwind CDN, inline critical, dedupe)
5. HTML (preload hero, dedupe root assets, `preload=none` on audio)
6. Audio (convert WAV, lazy sources)
7. Next.js potion (strict TS, next/image, build cache)
8. CI (caches, path filters)
9. Final verification vs baseline

No step changes URL structure or removes content, so SEO and existing links are preserved.