# Rudolf Westerholm — Baseline Metrics

Captured: 2026-12-06
Context: Before Section 9 verification (after Sections 2, 3, 5, 6, 8 completed)

## File sizes

| File | Size |
|------|------|
| `index.html` | ~466 lines (inline CSS + Tailwind CDN deferred) |
| `reach.html` | ~205 lines (Tailwind CDN deferred + site.css) |
| `styles.css` | 474 lines (legacy stylesheet, not referenced by HTML) |
| `shiro-nav.css` | 26 lines (inlined into index.html, no longer separately loaded) |
| `site.css` | 526 lines |
| `assets/` total | ~26 MB (down from ~29 MB originals in assets.backup/) |

### Largest images (after optimization)
| Image | Size | Dimensions |
|-------|------|------------|
| `assets/pohjanmaa-merisumu.jpg` | ~304 KB | 4016×6016 (thumbnail) |
| `assets/JapaniEfekti_cover.jpg` | ~1.5 MB | 3000×3000 |
| `assets/rudolf for image.jpeg` | ~87 KB | 1920×803 |
| `assets/Yle-logo_RGB_valkoinen.png` | ~23 KB | 4134×4134 |

## Tests / typecheck

- `npm test`: passes (no tests found, `--passWithNoTests`)
- `npx tsc --noEmit`: 0 errors in project source (`pages/`, `components/`, `lib/`, `scripts/`, `types/`)
  - Pre-existing errors only from `build/` CMake-generated `.ts` files (unrelated to this repo's source)

## CI workflows with dependency caching

| Workflow | Cache |
|----------|-------|
| `.github/workflows/keikka-events.yml` | `cache: 'npm'` (runs `npm ci`) |
| `.github/workflows/herkut.yml` | `cache: 'pip'` (runs `pip install`) |
| `.github/workflows/lokki-events.yml` | none (uses Node built-ins only, no install) |
| `.github/workflows/instagram-feed.yml` | none (uses Node built-ins only, no install) |
| `.github/workflows/verify-saunas.yml` | none (Python built-ins only, no install) |

## Notes

- Next.js `/potion` app (`pages/potion*`) is not built by CI; `.next/` exists locally but no deploy workflow runs `next build`
- Site is GitHub Pages static HTML (CNAME: `rudolfwesterholm.com`, `.nojekyll` present)
- Original images backed up in `assets.backup/` for rollback
