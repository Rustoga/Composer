import axios from 'axios'

const UA = 'KeikkaBot/1.0 (+https://rudolfwesterholm.com; rudolf@westerholm.com)'
const http = axios.create({
  headers: { 'User-Agent': UA, 'Accept-Language': 'fi-FI,fi;q=0.9,en;q=0.8' },
  timeout: 30000,
})

// Taxonomy caches
const artistCache = new Map()
const cityCache = new Map()
const venueCache = new Map()
const typeCache = new Map()

// Metal/rock band name patterns for genre inference
const METAL_BANDS = new Set([
  'deathstars', 'priest', 'king satan', 'blood command', 'mørket', 'nihiloxica',
  'amorphis', 'nightwish', 'children of bodom', 'ensiferum', 'wintersun',
  'stam1na', 'mokoma', 'kotiteollisuus', 'teräsbetoni', 'kurimus',
  'ghost', 'behemoth', 'slipknot', 'metallica', 'iron maiden', 'megadeth',
  'slayer', 'anthrax', 'testament', 'exodus', 'kreator', 'sodom', 'destruction',
  'cannibal corpse', 'morbid angel', 'death', 'obituary', 'suffocation',
  'napalm death', 'carcass', 'bolt thrower', 'entropy', 'benediction',
  'thirty seconds to mars', 'sólstafir', 'ereb altor', 'enisum', 'viikate',
  'stratovarius', 'nibiru ordeal', 'artkills', 'roju', 'split iris',
])

const ROCK_BANDS = new Set([
  'anssi kela', 'hiljaisuus', 'dingo', 'eppu normaali', 'leevi and the leavings',
  'juice leskinen', 'rauli badding sörensen', 'freeman', 'popeda', 'yö',
  'hurriganes', 'sleepy sleepers', 'british', 'yankee', 'm.a. numminen',
])

async function fetchAllTaxonomy(baseUrl, cache) {
  let page = 1
  while (page <= 50) {
    try {
      const res = await http.get(baseUrl, { params: { per_page: 100, page } })
      if (!res.data.length) break
      for (const item of res.data) {
        cache.set(item.id, item.name)
      }
      page++
    } catch (err) {
      console.warn(`Failed to fetch taxonomy ${baseUrl}: ${err.message}`)
      break
    }
  }
  console.log(`Cached ${cache.size} items from ${baseUrl}`)
}

async function fetchEvents() {
  console.log('Fetching events from meteli.net (newest first)...')
  const events = []
  let page = 1
  const perPage = 100

  while (page <= 30) {
    try {
      const res = await http.get('https://www.meteli.net/wp-json/wp/v2/tapahtuma', {
        params: { per_page: perPage, page, orderby: 'date', order: 'desc' }
      })

      if (!res.data.length) break

      events.push(...res.data)
      page++
    } catch (err) {
      console.warn(`Page ${page} failed: ${err.message}`)
      break
    }
  }

  return events
}

function slug(s) {
  return String(s || 'event')
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, '-')
    .replace(/^-+|-+$/g, '')
    .slice(0, 80)
}

function parseIso(s) {
  if (!s) return null
  const d = new Date(s)
  if (isNaN(d.getTime())) return null
  const y = d.getUTCFullYear()
  if (y < 2000 || y > 2100) return null
  return d
}

function isFuture(d) {
  if (!d) return false
  const today = new Date()
  today.setHours(0, 0, 0, 0)
  return d.getTime() >= today.getTime()
}

function toHelsinkiIso(d) {
  const pt = new Intl.DateTimeFormat('en-CA', {
    timeZone: 'Europe/Helsinki',
    year: 'numeric', month: '2-digit', day: '2-digit',
    hour: '2-digit', minute: '2-digit', second: '2-digit',
    hour12: false,
  }).formatToParts(d)
  const o = Object.fromEntries(pt.map((p) => [p.type, p.value]))
  const tz = new Intl.DateTimeFormat('en-CA', { timeZone: 'Europe/Helsinki', timeZoneName: 'shortOffset' }).formatToParts(d)
  const tzName = tz.find((p) => p.type === 'timeZoneName')?.value || '+00:00'
  let offset = '+00:00'
  const m = tzName.match(/([+-])(\d{1,2}):?(\d{2})?/)
  if (m) {
    const sign = m[1]
    const h = String(m[2]).padStart(2, '0')
    const min = String(m[3] || '00').padStart(2, '0')
    offset = `${sign}${h}:${min}`
  }
  return `${o.year}-${o.month}-${o.day}T${o.hour}:${o.minute}:${o.second}${offset}`
}

function inferGenre(title, artists = []) {
  const t = (title || '').toLowerCase()
  const allText = [t, ...artists.map(a => a.toLowerCase())].join(' ')

  // Check for techno/electronic keywords
  if (/techno|house|edm|electronic|resident advisor|ra\.co|club night|dj set|b2b|rave|trance|psytrance|hardstyle|hardcore|gabber|breakbeat|drum and bass|dnb|jungle|dubstep|ambient|idm|glitch|minimal|deep house|tech house|progressive house/.test(allText)) return 'Techno'

  // Check for metal keywords in title or artist names
  if (/\bmetal\b|\bpunk\b|\bhardcore\b|black metal|death metal|thrash|power metal|folk metal|heavy metal|sludge|doom|blackgaze|post-rock|post-metal|math rock|shoegaze|noise|industrial|ebm|synth|grind|deathcore|metalcore|death/.test(allText)) return 'Metal'

  // Check known metal bands
  for (const band of METAL_BANDS) {
    if (allText.includes(band)) return 'Metal'
  }

  // Check known rock bands
  for (const band of ROCK_BANDS) {
    if (allText.includes(band)) return 'Rock'
  }

  if (/rock\b/.test(allText)) return 'Rock'

  return null
}

const TARGET_GENRES = new Set(['Techno', 'Metal', 'Rock', 'Electronic'])
const EXCLUDED_GENRES = new Set(['Jazz'])

const VENUES = {
  kaiku: { name: 'Kaiku', street: 'Kaikukatu 4', locality: 'Helsinki', lat: 60.1837586, lon: 24.9599029 },
  postbar: { name: 'Post Bar', street: 'Kaikukatu 2', locality: 'Helsinki', lat: 60.1831931, lon: 24.9591026 },
  aaniwalli: { name: 'Ääniwalli', street: 'Pälkäneentie 13 B', locality: 'Helsinki', lat: 60.1952946, lon: 24.9497129 },
  ontherocks: { name: 'On the Rocks', street: 'Pohjoinen Rautatiekatu 21–23', locality: 'Helsinki', lat: 60.1695, lon: 24.9347 },
  barloose: { name: 'Bar Loose', street: 'Fredrikinkatu 49', locality: 'Helsinki', lat: 60.1669, lon: 24.9347 },
  lipsip: { name: 'Lip and Sip Bar & Bistro', street: '', locality: 'Helsinki', lat: null, lon: null },
  tavastia: { name: 'Tavastia Klubi', street: 'Urheilukatu 4–6', locality: 'Helsinki', lat: 60.1667, lon: 24.9408 },
  semaffe: { name: 'Semafori', street: '', locality: 'Helsinki', lat: null, lon: null },
  mindsclub: { name: "Mindi's Club", street: '', locality: 'Helsinki', lat: null, lon: null },
}

function resolveVenue(rawName) {
  const key = String(rawName || '').toLowerCase().trim()
  for (const v of Object.values(VENUES)) {
    const vk = v.name.toLowerCase()
    if (key === vk || key.includes(vk.split(' ')[0]) || vk.includes(key)) {
      return { ...v, known: true }
    }
  }
  return { name: rawName || 'Unknown Venue', street: '', locality: 'Helsinki', lat: null, lon: null, known: false }
}

function haversineKm(lat1, lon1, lat2, lon2) {
  const toRad = (d) => (d * Math.PI) / 180
  const R = 6371
  const dLat = toRad(lat2 - lat1)
  const dLon = toRad(lon2 - lon1)
  const a = Math.sin(dLat / 2) ** 2 + Math.cos(toRad(lat1)) * Math.cos(toRad(lat2)) * Math.sin(dLon / 2) ** 2
  return 2 * R * Math.atan2(Math.sqrt(a), Math.sqrt(1 - a))
}

function walkingMin(km) {
  const min = (km / 5) * 60
  if (min < 1) return '< 1 min'
  if (min < 60) return `${Math.round(min)} min`
  const h = Math.floor(min / 60)
  const m = Math.round(min % 60)
  return m === 0 ? `${h} h` : `${h} h ${m} min`
}

const STATION = { lat: 60.170937, lon: 24.941451, name: 'Helsinki Central Railway Station' }

function stationDistance(lat, lon) {
  if (lat == null || lon == null) return { km: null, walking: null }
  const km = haversineKm(STATION.lat, STATION.lon, lat, lon)
  return { km: Number(km.toFixed(2)), walking: walkingMin(km) }
}

function normalizePrice(text) {
  if (!text) return { priceEur: null, priceText: 'Liput / Tickets', isFree: false, payment: 'Paid' }
  const low = text.toLowerCase()
  if (/ilmainen|vapaa\s*pääsy|maksuton|\bfree\b|no charge|0\s?€|€\s?0/.test(low)) {
    return { priceEur: 0, priceText: 'Ilmainen / Free', isFree: true, payment: 'Free' }
  }
  const m = text.match(/(\d+[.,]\d{1,2})\s*€/)
  if (m) {
    const p = parseFloat(m[1].replace(',', '.'))
    return { priceEur: p, priceText: `from €${p}`, isFree: false, payment: 'Paid' }
  }
  const m2 = text.match(/(\d+)\s*€/)
  if (m2) {
    const p = parseFloat(m2[1])
    return { priceEur: p, priceText: `from €${p}`, isFree: false, payment: 'Paid' }
  }
  if (/alk\.?\s*(\d+)/i.test(text)) {
    const p = parseFloat(text.match(/alk\.?\s*(\d+)/i)[1])
    return { priceEur: p, priceText: `alk. ${p} €`, isFree: false, payment: 'Paid' }
  }
  return { priceEur: null, priceText: 'Liput / Tickets', isFree: false, payment: 'Paid' }
}

async function run() {
  // Pre-fetch all taxonomies
  await Promise.all([
    fetchAllTaxonomy('https://www.meteli.net/wp-json/wp/v2/artistit', artistCache),
    fetchAllTaxonomy('https://www.meteli.net/wp-json/wp/v2/kaupunki', cityCache),
    fetchAllTaxonomy('https://www.meteli.net/wp-json/wp/v2/paikka', venueCache),
    fetchAllTaxonomy('https://www.meteli.net/wp-json/wp/v2/tyyppi', typeCache),
  ])

  const rawEvents = await fetchEvents()
  console.log(`Fetched ${rawEvents.length} raw events (newest first)`)

  const parsed = []
  const seen = new Set()
  for (const ev of rawEvents) {
    const start = parseIso(ev.date_gmt || ev.date)
    if (!isFuture(start)) continue

    const title = ev.title?.rendered || ''
    if (!title || title.length < 3) continue

    // Build artist names for genre inference
    const artists = (ev.artistit || []).map(id => artistCache.get(id)).filter(Boolean)
    const artistStr = artists.join(', ') || ''

    const genre = inferGenre(title, artists)
    if (!genre || !TARGET_GENRES.has(genre)) continue
    if (EXCLUDED_GENRES.has(genre)) continue

    // Build venue name
    const venueIds = ev.paikka || []
    const venueNames = venueIds.map(id => venueCache.get(id)).filter(Boolean)
    const venueStr = venueNames.join(', ') || ''

    // Build city name
    const cityIds = ev.kaupunki || []
    const cityNames = cityIds.map(id => cityCache.get(id)).filter(Boolean)
    const cityStr = cityNames.join(', ') || 'Helsinki'

    // Build type
    const typeIds = ev.tyyppi || []
    const typeNames = typeIds.map(id => typeCache.get(id)).filter(Boolean)
    const typeStr = typeNames.join(', ') || ''

    const v = resolveVenue(venueStr)
    const dist = stationDistance(v.lat, v.lon)
    const price = normalizePrice('')

    // Try to get image from yoast_head_json og:image
    let imageUrl = ''
    if (ev.yoast_head_json?.schema?.['@graph']) {
      for (const item of ev.yoast_head_json.schema['@graph']) {
        if (item.image?.url) {
          imageUrl = item.image.url
          break
        }
        if (item['@type'] === 'ImageObject' && item.url) {
          imageUrl = item.url
          break
        }
      }
    }

    const fullUrl = ev.link || `https://www.meteli.net/tapahtuma/${ev.slug}/`

    // Dedupe by title + date + venue
    const dedupeKey = `${title.toLowerCase()}|${start.toISOString().slice(0, 10)}|${v.name.toLowerCase()}`
    if (seen.has(dedupeKey)) continue
    seen.add(dedupeKey)

    parsed.push({
      id: slug(`meteli-${title}-${start.toISOString().slice(0, 10)}`),
      title: `${artistStr ? artistStr + ': ' : ''}${title}`,
      date: toHelsinkiIso(start),
      location: v.name,
      street: v.street,
      region: cityStr,
      lat: v.lat,
      lon: v.lon,
      mainGenre: genre,
      subgenre: typeStr,
      priceEur: price.priceEur,
      isFree: price.isFree,
      priceText: price.priceText,
      payment: price.payment,
      ticketUrl: fullUrl,
      eventUrl: fullUrl,
      mapsUrl: v.lat != null && v.lon != null
        ? `https://www.google.com/maps/search/?api=1&query=${v.lat},${v.lon}`
        : `https://www.google.com/maps/search/?api=1&query=${cityStr}`,
      audienceTag: '',
      shortDesc: '',
      tags: [genre],
      stationKm: dist.km,
      stationWalking: dist.walking,
      source: 'meteli.net',
      imageUrl,
    })
  }

  // Sort by date
  parsed.sort((a, b) => (a.date || '').localeCompare(b.date || ''))

  // Print first 10
  console.log('\n=== FIRST 10 PARSED GIGS ===')
  for (const gig of parsed.slice(0, 10)) {
    console.log(JSON.stringify(gig, null, 2))
  }

  console.log(`\nTotal parsed: ${parsed.length}`)
}

run().catch(err => {
  console.error(err)
  process.exit(1)
})