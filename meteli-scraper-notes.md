# meteli.net Scraper Configuration (WORKING)

## Working Endpoint
- **WordPress REST API**: `https://www.meteli.net/wp-json/wp/v2/tapahtuma`
- **Custom Post Type**: `tapahtuma` (events)
- **Taxonomies**:
  - `artistit` (artists) - https://www.meteli.net/wp-json/wp/v2/artistit
  - `kaupunki` (cities) - https://www.meteli.net/wp-json/wp/v2/kaupunki
  - `paikka` (venues) - https://www.meteli.net/wp-json/wp/v2/paikka
  - `tyyppi` (types) - https://www.meteli.net/wp-json/wp/v2/tyyppi

## Query Parameters
- Sort by date descending (`orderby=date&order=desc`) to get newest/future events first
- Per page: 100
- Filter future events in memory (post date = event creation date, not event date)

## Data Structure
Each event has:
- `title.rendered` - Event title
- `date_gmt` / `date` - Post creation date (use for sorting)
- `link` - Event URL
- `artistit` - Array of artist taxonomy IDs
- `kaupunki` - Array of city taxonomy IDs
- `paikka` - Array of venue taxonomy IDs
- `tyyppi` - Array of type taxonomy IDs
- `featured_media` - Always 0 (no images)
- `yoast_head_json` - SEO data, no og:image
- `acf` - Empty array

## Image Handling
- **No images available**: `featured_media=0`, HTML pages blocked by Cloudflare (403), no og:image in yoast_head_json
- Leave `imageUrl` empty in output

## Genre Inference (UPDATED: check music genres FIRST)
1. Check title + artist names for music genre keywords:
   - **Techno**: techno, house, edm, electronic, dj set, rave, club night, etc.
   - **Metal**: metal, punk, hardcore, death metal, black metal, thrash, etc.
   - **Rock**: rock
2. Check known band names (Metal: Dream Theater, Within Temptation, Thirty Seconds to Mars, etc.; Rock: Anssi Kela, Dingo, etc.)
3. Non-music filter (lasten, kids, teatteri, theater, etc.) - applied AFTER music checks

## Venue Resolution
- Match venue names against known Helsinki venues (Kaiku, Post Bar, Ääniwalli, On the Rocks, Bar Loose, Tavastia, etc.)
- Calculate distance from Helsinki Central Railway Station

## Results (as of 2026-12-10)
- 6 future events found in target genres (Metal, Rock)
- Events: Pyhä Yö (3 dates), Thirty Seconds to Mars, Dream Theater, Within Temptation

## Integration
Added to `fetch-keikka-events.mjs` as `fetchMeteliNet()` function using the same schema as other sources.
Uses axios for HTTP requests, pre-fetches all taxonomies, processes events in memory.