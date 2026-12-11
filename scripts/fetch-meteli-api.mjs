import { writeFile } from 'node:fs/promises'
import axios from 'axios'

const UA = 'KeikkaBot/1.0 (+https://rudolfwesterholm.com; rudolf@westerholm.com)'
const http = axios.create({
  headers: { 'User-Agent': UA, 'Accept': 'application/json' },
  timeout: 60000,
})

const METELI_API = 'https://www.meteli.net/wp-json/wp/v2'

async function fetchJson(url, params) {
  const res = await http.get(url, { params })
  return res.data
}

function slug(s) {
  return String(s || 'event')
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, '-')
    .replace(/^-+|-+$/g, '')
    .slice(0, 80)
}

// Simple hardcoded maps for common taxonomies (from earlier API calls)
const CITY_MAP = new Map([
  [4, 'Helsinki'], [18, 'Espoo'], [74, 'Jyväskylä'], [77, 'Järvenpää'], [299, 'Tampere'],
  [16, 'Enonkoski'], [17, 'Enontekiö'], [19, 'Eura'], [20, 'Eurajoki'], [21, 'Evijärvi'],
  [22, 'Finström'], [23, 'Forssa'], [24, 'Föglö'],
])

const VENUE_MAP = new Map([
  [6530, 'Veikkaus Arena'], [3768, 'Paviljonki'], [5608, 'TTT Klubi'], [4886, 'Savoy'],
  [3020, 'Meilahden kirkko'], [5702, 'Töölön kirkko'], [7079, 'Järvenpää-talo'],
])

const ARTIST_MAP = new Map([
  [7348, '30 Seconds To Mars (USA)'], [9225, 'Raskasta Joulua'], [8659, 'Ina Forsman'],
  [8507, 'Club For Five'], [7676, 'Akademiska Damkören'], [7677, 'Akademiska Sångföreningen'],
  [9143, 'Rajaton'],
])

const TYPE_MAP = new Map([
  [20625, 'Tapahtuma'], [20626, 'Festivaali'],
])

async function fetchMeteliEvents() {
  const events = []
  let page = 1
  const perPage = 100
  const today = new Date()
  today.setHours(0, 0, 0, 0)

  while (true) {
    console.log(`Fetching page ${page}...`)
    const data = await fetchJson(`${METELI_API}/tapahtuma`, {
      per_page: perPage,
      page,
      _embed: true,
      orderby: 'date',
      order: 'asc',
      after: today.toISOString(),
    })

    if (!data.length) break

    for (const ev of data) {
      const eventDate = new Date(ev.date)
      if (eventDate < today) continue

      const cityIds = ev.kaupunki || []
      const city = cityIds.map(id => CITY_MAP.get(id)).filter(Boolean).join(', ') || 'Tuntematon'

      const venueIds = ev.paikka || []
      const venue = venueIds.map(id => VENUE_MAP.get(id)).filter(Boolean).join(', ') || 'Tuntematon'

      const artistIds = ev.artistit || []
      const artists = artistIds.map(id => ARTIST_MAP.get(id)).filter(Boolean).join(', ')

      const typeIds = ev.tyyppi || []
      const types = typeIds.map(id => TYPE_MAP.get(id)).filter(Boolean).join(', ')

      const title = artists ? `${artists} – ${ev.title.rendered}` : ev.title.rendered

      let imageUrl = null
      if (ev.featured_media && ev._embedded?.['wp:featuredmedia']?.length) {
        const media = ev._embedded['wp:featuredmedia'][0]
        imageUrl = media.source_url || media.media_details?.sizes?.large?.source_url || media.media_details?.sizes?.medium?.source_url || media.media_details?.sizes?.thumbnail?.source_url
      }

      events.push({
        id: `meteli-${ev.id}`,
        title,
        date: ev.date,
        venue,
        city,
        artists,
        type: types || 'Tapahtuma',
        eventUrl: ev.link,
        imageUrl,
        price: null,
        ticketUrl: null,
        source: 'meteli.net',
      })
    }

    if (data.length < perPage) break
    page++
    if (page > 50) break
  }

  console.log(`Meteli.net: ${events.length} upcoming events`)
  return events
}

async function run() {
  const events = await fetchMeteliEvents()

  const output = {
    generatedAt: new Date().toISOString(),
    source: 'https://www.meteli.net/wp-json/wp/v2/tapahtuma',
    total: events.length,
    events,
  }

  await writeFile('meteli-gigs.json', JSON.stringify(output, null, 2) + '\n', 'utf8')
  console.log('Saved to meteli-gigs.json')
}

run().catch(err => {
  console.error(err)
  process.exit(1)
})