# Kilo Project Board — Iltawiki Voice Protection & Sleep Video

## Status (as of 2026-12-08)
- **IN PROGRESS**: voice-protect on `Iltawiki_Kapybara Ja Varpunen.wav` (160 MB, background PID)
- **COMPLETED**: voice-protect on `Iltawiki_Pensaskoira_music_2.wav` (speaker-sim 0.361)
- **COMPLETED**: Video render `Iltawiki_Pensaskoira_music_2_blue_final.mp4` (7.1 MB)
- **COMPLETED**: YouTube upload `Iltawiki_Pensaskoira_music_2_blue.mp4` → https://www.youtube.com/watch?v=myzc_n9ivic (private)
- **COMPLETED**: OAuth authorization done (token.json saved)

---

## Folder Structure

### `/Users/shind/Dropbox/2026-2027/Alters/iltawiki/` (source assets)
| File | Purpose |
|---|---|
| `Iltawiki_VideoBase.png` | Background image (1920x1080, warm brown ~#2C2823) |
| `Iltawiki_base_blue.png` | Blue background (1920x1080, ~#1A2334) |
| `Iltawiki.png`, `Iltawiki2.png`, `Iltawiki3.png` | Alt backgrounds (2100x1500) |
| `Iltawiki.psd` | Photoshop source |
| `Iltawiki_Pensaskoira.wav` | Original audio (no music) |
| `Iltawiki_Pensaskoira_music.wav` | Audio with music v1 |
| `Iltawiki_Pensaskoira_music_2.wav` | Audio with music v2 |
| `Iltawiki_Pensaskoira_music_2_2.wav` | Audio with music v2 (alt) |
| `Iltawiki_Estuaari Ja Tupikielet.wav` | Audio v3 |
| `Iltawiki_Kapybara Ja Varpunen.wav` | **CURRENT TARGET** — Audio v4 (160 MB) |
| `Iltawiki_pensaskoira.png` | Title card reference |
| `Iltawiki_pensaskoira_reference.png` | Reference for text placement |
| `test_pensaskoira_title.png` | Test title card |
| `iltalukeminen_disclaimer.wav` | Disclaimer audio |
| `iltawiki_Suokoira_1stDraft.wav` | Alternative audio |
| `Iltawiki_Base Project/` | Ableton project folder |

---

### `/Users/shind/Documents/GitHub/voice-protect/` (AI voice-cloning protection CLI)
| File | Purpose |
|---|---|
| `cli.py` | Entry point: `--input`, `--output`, `--strength low\|medium\|high`, `--verify-compression`, `--device` |
| `attacker.py` | PGD-style adversarial protection + EOT augmentation + speaker-embedding disruption |
| `masking.py` | Psychoacoustic masking thresholds (E2E-VGuard style) + differentiable mel loss |
| `verify.py` | SNR/PESQ/STOI + speaker-sim metrics, AAC round-trip compression survival |
| `utils.py` | Audio I/O |
| `speaker_encoder.py` | ECAPA-TDNN speaker embedding model |
| `requirements.txt` | Python deps |
| `input/` | Source WAVs to protect |
| `output/` | Protected WAVs |

**Key metric**: roundtrip_speaker_sim — lower = more disruption to AI voice cloning. Target < 0.7.

---

### `/Users/shind/Documents/GitHub/good-noise/` (sleep video rendering)
| File | Purpose |
|---|---|
| `render.py` | Renders protected WAV + background image → MP4 |
| `youtube_oauth.py` | One-time OAuth authorization |
| `youtube_upload.py` | Upload video to YouTube (with --publish-at for scheduling) |
| `output/` | Rendered MP4s + thumbnails |

**Current `render.py` settings:**
- Resolution: 1920x1080
- Font: Iowan Old Style
- Text color: #F1BF66
- Text: extracted from audio filename (strip `Iltawiki_` prefix)
- Text position: lower-center (~72% down)
- Zoom: smooth slow zoom (3-5% over full video), no shaking
- Fade to black: starts at 07:00
- No audio visualizer

---

## Render Command Template

```bash
cd /Users/shind/Documents/GitHub/good-noise
python3 render.py \
  --audio "/Users/shind/Documents/GitHub/voice-protect/output/Iltawiki_Kapybara Ja Varpunen_protected.wav" \
  --image "/Users/shind/Dropbox/2026-2027/Alters/iltawiki/Iltawiki_base_blue.png" \
  --title "Kapybara Ja Varpunen" \
  --output "/Users/shind/Documents/GitHub/good-noise/output/Iltawiki_Kapybara Ja Varpunen.mp4" \
  --thumbnail "/Users/shind/Documents/GitHub/good-noise/output/Iltawiki_Kapybara Ja Varpunen_thumbnail.jpg"
```

---

## Voice-Protect Command Template

```bash
cd /Users/shind/Documents/GitHub/voice-protect
source .venv/bin/activate
python cli.py --input input/Iltawiki_Kapybara Ja Varpunen.wav --output output --strength medium --verify-compression --device mps
```

---

## YouTube Upload (automated via API)

### Upload (each video)
```bash
cd /Users/shind/Documents/GitHub/good-noise
python3 youtube_upload.py \
  --video "/path/to/video.mp4" \
  --title "Iltawiki - <ArticleName> <NNN>" \
  --description "..." \
  --privacy private \
  --publish-at "2026-12-15T17:00:00Z"
```

**Title template:** `Iltawiki - <ArticleName> <NNN>` (e.g. `Iltawiki - Kapybara Ja Varpunen 003`)

**Description template:**
```
Hei ja tervetuloa iltawikin pariin. Toivottavasti viihdyt.

--

Lähde: <ArticleName> – Wikipedia (https://fi.wikipedia.org/wiki/<ArticleSlug>)
Lähde: <ArticleName2> – Wikipedia (https://fi.wikipedia.org/wiki/<ArticleSlug2>)
Tekijät: Wikipedian muokkaajat

Lisenssi: Creative Commons Nimeä-JaaSamoin 4.0 Kansainvälinen (CC BY-SA 4.0)

Lisenssiehdot: https://creativecommons.org/licenses/by-sa/4.0/deed.fi

Tämä video on alkuperäisen tekstin pohjalta tehty johdannaisteos, ja se on julkaistu samalla CC BY-SA 4.0 -lisenssillä.
```

**Scheduling:** Every Tuesday at 19:00 Finnish time (EET/UTC+2) = 17:00 UTC. Use `--publish-at` with RFC 3339 format.

**Scripts:** `youtube_oauth.py`, `youtube_upload.py` in `/Users/shind/Documents/GitHub/good-noise/`

---

## How to Resume After Quota Reset
1. Read this board file: `/Users/shind/Documents/GitHub/Composer/PROJECT_BOARD_ILTAWIKI.md`
2. Check if voice-protect finished: `ls /Users/shind/Documents/GitHub/voice-protect/output/`
3. If finished, run render.py, then youtube_upload.py with --publish-at for next Tuesday 19:00 Finnish time
