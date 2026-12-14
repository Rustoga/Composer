import { writeFile } from 'node:fs/promises'
import axios from 'axios'

// Keikka - gig scraper for rudolfwesterholm.com/keikka
// Sources: Helsinki Linked Events API, meteli.net, Resident Advisor, venue sites.
// Output: keikka/keikka.json matching the frontend schema.

const UA = 'KeikkaBot/1.0 (+https://rudolfwesterholm.com; rudolf@westerholm.com)'
const http = axios.create({
  headers: { 'User-Agent': UA, 'Accept-Language': 'fi-FI,fi;q=0.9,en;q=0.8' },
  timeout: 30000,
})

// Regex-based HTML parsing (no DOM dependency - runs on any Node version).
function attr(html, name) {
  const m = new RegExp(`${name}\\s*=\\s*["']([^"']*)["']`, 'i').exec(html)
  return m ? m[1] : ''
}
function firstText(html, tags) {
  for (const t of tags) {
    const m = new RegExp(`<${t}[^>]*>([\\s\\S]*?)<\\/${t}>`, 'i').exec(html)
    if (m) return stripHtml(m[1])
  }
  return ''
}
function firstLink(html, baseUrl) {
  const m = /<a[^>]+href\s*=\s*["']([^"']*)["']/i.exec(html)
  if (!m) return ''
  const u = m[1]
  try {
    return u.startsWith('http') ? u : new URL(u, baseUrl).href
  } catch (e) {
    return u
  }
}
function eventBlocks(html) {
  // Split into candidate event containers; fall back to whole-html chunks.
  const blockRe = /<article[\s\S]*?<\/article>|<div[^>]+(?:class=["'][^"']*(?:event|tapahtuma|gig|keikka)[^"']*)["'][\s\S]*?<\/div>|<li[\s\S]*?<\/li>/gi
  const blocks = [...html.matchAll(blockRe)].map((m) => m[0])
  if (!blocks.length) {
    // crudely split on repeated event anchors
    return html.split(/<a\s/i).slice(1).map((s) => '<a' + s)
  }
  return blocks
}
function parseBlock(block) {
  const title = firstText(block, ['h1', 'h2', 'h3', 'h4']) || stripHtml(attr(block, 'title')) || ''
  const dateText = attr(block, 'datetime') || firstText(block, ['time']) || ''
  const venue = ''
  const url = ''
  return { title, dateText, venue, url }
}

// Parse Post Bar events: doors time in <div class="admission-info">Doors: 22-05</div>
// and date in <time datetime="2026-12-18">, event link in <a class="event-link">
function parsePostBarBlock(block, baseUrl) {
  // Title in <h3 class="event-title header"> with spans
  const titleMatch = block.match(/<h3[^>]+class=["']event-title header[^"']*["'][^>]*>([\s\S]*?)<\/h3>/i)
  let title = titleMatch ? stripHtml(titleMatch[1]) : ''
  if (!title || title.length < 3) {
    title = firstText(block, ['h1', 'h2', 'h3', 'h4']) || ''
  }
  if (!title || title.length < 3) return null

  // Date from <time datetime="2026-12-18">
  const dateMatch = block.match(/<time[^>]+datetime=["']([^"']*)["']/i)
  let dateText = dateMatch ? dateMatch[1] : ''
  if (!dateText) {
    dateText = firstText(block, ['time']) || ''
  }

  // Door time from <div class="admission-info">Doors: 22-05</div>
  const doorsMatch = block.match(/<div[^>]+class=["']admission-info[^"']*["'][^>]*>([\s\S]*?)<\/div>/i)
  let doorTime = ''
  if (doorsMatch) {
    const doorsText = stripHtml(doorsMatch[1])
    const timeMatch = doorsText.match(/Doors?:\s*(\d{1,2})[-:](\d{2})/i)
    if (timeMatch) {
      doorTime = `${timeMatch[1]}:${timeMatch[2]}`
      // Combine date + door time
      if (dateText && !dateText.includes('T')) {
        dateText = `${dateText}T${doorTime}:00`
      }
    }
  }

  // Event URL from <a class="event-link">
  const urlMatch = block.match(/<a[^>]+class=["']event-link[^"']*["'][^>]*href=["']([^"']*)["']/i)
  const url = urlMatch ? (urlMatch[1].startsWith('http') ? urlMatch[1] : new URL(urlMatch[1], baseUrl).href) : firstLink(block, baseUrl)

  return { title, dateText, venue: '', url }
}

// Parse Kaiku events: Astro site with schema.org markup
// <article itemscope itemtype="http://schema.org/Event">
//   <div itemprop="startDate" content="Fri Dec 11 2026 11:00:15 GMT+0000 (Coordinated Universal Time)">
//   <div itemprop="name" class="title">DJ AYA (CH)</div>
//   <a href="https://www.eventu.al/en/event/...">
function parseKaikuBlock(block, baseUrl) {
  // Title from <div itemprop="name" class="title">
  const titleMatch = block.match(/<div[^>]+itemprop=["']name["'][^>]*class=["']title["'][^>]*>([\s\S]*?)<\/div>/i)
  let title = titleMatch ? stripHtml(titleMatch[1]) : ''
  if (!title || title.length < 3) return null

  // Date from <div itemprop="startDate" content="Fri Dec 11 2026 11:00:15 GMT+0000 (Coordinated Universal Time)">
  const dateMatch = block.match(/<div[^>]+itemprop=["']startDate["'][^>]*content=["']([^"']*)["']/i)
  let dateText = dateMatch ? dateMatch[1] : ''
  if (!dateText) return null

  // Event URL from first link
  const url = firstLink(block, baseUrl)

  return { title, dateText, venue: '', url }
}

// Parse On the Rocks events: <article> with <span class="date-info">pe 11.12.2026 / ovet klo 20:00</span>
// Genre from class: tapahtumaluokka-metal, tapahtumaluokka-rock, tapahtumaluokka-dj, etc.
function parseOnTheRocksBlock(block, baseUrl) {
  const title = firstText(block, ['h1', 'h2', 'h3', 'h4']) || ''
  if (!title || title.length < 3) return null

  // Date is in <span class="date-info">pe 11.12.2026 / ovet klo 20:00</span>
  const dateMatch = block.match(/<span[^>]+class=["']date-info["'][^>]*>([\s\S]*?)<\/span>/i)
  let dateText = dateMatch ? stripHtml(dateMatch[1]) : ''
  // Also try to find datetime in time tag
  if (!dateText) {
    dateText = attr(block, 'datetime') || firstText(block, ['time']) || ''
  }

  // Extract genre from article class: tapahtumaluokka-metal, tapahtumaluokka-rock, etc.
  let genre = null
  const genreMatch = block.match(/tapahtumaluokka-(\w+)/i)
  if (genreMatch) {
    const g = genreMatch[1].toLowerCase()
    if (g === 'metal' || g === 'punk' || g === 'hardcore' || g === 'industrial') genre = 'Metal'
    else if (g === 'rock' || g === 'pop' || g === 'iskelma' || g === 'folk' || g === 'other') genre = 'Rock'
    else if (g === 'dj' || g === 'techno' || g === 'electronic' || g === 'house' || g === 'edm') genre = 'Techno'
    else if (g === 'soul-rnb' || g === 'rap' || g === 'stand-up') genre = null
  }

  const url = firstLink(block, baseUrl)
  return { title, dateText, url, genre }
}

const API_BASE = 'https://api.hel.fi/linkedevents/v1/event/'
const STATION = { lat: 60.170937, lon: 24.941451, name: 'Helsinki Central Railway Station' }
const TODAY = new Date()
TODAY.setHours(0, 0, 0, 0)

const TARGET_GENRES = new Set(['Techno', 'Metal', 'Rock', 'Electronic'])
const EXCLUDED_GENRES = new Set(['Jazz'])

// Known Helsinki venue coordinates for distance + resolution fallback.
const VENUES = {
  kaiku: { name: 'Kaiku', street: 'Kaikukatu 4', locality: 'Helsinki', lat: 60.1837586, lon: 24.9599029 },
  postbar: { name: 'Post Bar', street: 'Kaikukatu 2', locality: 'Helsinki', lat: 60.1831931, lon: 24.9591026 },
  aaniwalli: { name: 'Ääniwalli', street: 'Pälkäneentie 13 B', locality: 'Helsinki', lat: 60.1952946, lon: 24.9497129 },
  ontherocks: { name: 'On the Rocks', street: 'Pohjoinen Rautatiekatu 21–23', locality: 'Helsinki', lat: 60.1695, lon: 24.9347 },
  lepakkomies: { name: 'Lepakkomies', street: 'Pursimiehenkatu 10–12', locality: 'Helsinki', lat: 60.1679, lon: 24.9428 },
  barloose: { name: 'Bar Loose', street: 'Fredrikinkatu 49', locality: 'Helsinki', lat: 60.1669, lon: 24.9347 },
  lipsip: { name: 'Lip and Sip Bar & Bistro', street: '', locality: 'Helsinki', lat: null, lon: null },
  tavastia: { name: 'Tavastia Klubi', street: 'Urheilukatu 4–6', locality: 'Helsinki', lat: 60.1667, lon: 24.9408 },
  semaffe: { name: "Semafori", street: '', locality: 'Helsinki', lat: null, lon: null },
  mindsclub: { name: "Mindi's Club", street: '', locality: 'Helsinki', lat: null, lon: null },
}

function slug(s) {
  return String(s || 'event')
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, '-')
    .replace(/^-+|-+$/g, '')
    .slice(0, 80)
}

function stripHtml(s) {
  return String(s || '')
    .replace(/<[^>]*>/g, ' ')
    .replace(/&nbsp;/gi, ' ')
    .replace(/&amp;/gi, '&')
    .replace(/&lt;/gi, '<')
    .replace(/&gt;/gi, '>')
    .replace(/&quot;/gi, '"')
    .replace(/&#39;/gi, "'")
    .replace(/&apos;/gi, "'")
    .replace(/\s+/g, ' ')
    .trim()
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

function stationDistance(lat, lon) {
  if (lat == null || lon == null) return { km: null, walking: null }
  const km = haversineKm(STATION.lat, STATION.lon, lat, lon)
  return { km: Number(km.toFixed(2)), walking: walkingMin(km) }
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
  return d.getTime() >= TODAY.getTime()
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

function inferGenre(title) {
  const t = (title || '').toLowerCase()
  // Exclude obvious non-music events first.
  const nonMusic = /lasten|kids|junior|perhe|family|luento|lecture|seminaari|workshop|jooga|yoga|teatteri|theater|näytelmä|elokuva|kino|cinema|meditaatio|mindfulness|jumppa|liikunta|urheilu|messut|expo|markkinat|kirjasto|library|satutunti|askartelu|peli|turnaus|kilpailu|kurssi|koulutus|opetus|luonto|retki|kävely|opastettu|kierros|näyttely|exhibition|galleria|taide|art|design|pop-up|myyjäiset|kirppis|ruoka|food|ravintola|kahvi|olut|beer|viini|wine|panimo|brewery|risteily|cruise|laiva|boat|ferry|sauna|uima|uinti|kuntosali|gym|hiihto|luistelu|jumppa|jumala|seurakunta|kirkko|church|messu|ehtoollinen|risti|siunaus|kaste|häät|risteys|risteily|puurojuhla|kahvila|brunch|lounas|iltapäivä|aamupala|kahvipöytä|pöytä|syöpä|terveys|neuvo|ohjaus|ryhmä|kierto|kierros|kierros|kierros|kierros/.test(t)
  if (nonMusic) return null
  if (/techno|house|edm|electronic|resident advisor|ra\.co|club night|dj set|b2b|rave|disco|disko|club\b|dj\b|afterparty|after party|warm.?up|warmup|all.night|allnight|until dawn|late.night|latenight|party\b|blanca|dj boring|dj aya|winter solstice|pimeä aika|tapanin|posse|all.night|solstice|dark.?time|midwinter|yule|joulu|christmas|new.year|nye|nye\b|nyy|nytår/.test(t)) return 'Techno'
  if (/\bmetal\b|\bpunk\b|\bhardcore\b|black metal|death metal|thrash|power metal|folk metal|heavy metal|sludge|doom|blackgaze|post-rock|post-metal|math rock|shoegaze|noise|industrial|ebm|synth|combichrist|marinas rest|marine rest|ocean\b|psychonaut|pothamus|krypta|hauta|wizard|shiraz lane|louder than hell|grave|crypt|tomb|burial|funeral|doom|sludge|blackgaze|marinas rest|the ocean/.test(t)) return 'Metal'
  if (/rock\b|indie|pop.?rock|punk|alternative|garage|grunge|stoner|psychedelic|prog|progressive|k30|club\b|anvil|blanca|dj boring|guilty pleasures|paha vaanii|saint nia|st\. aurora|birthday bash|lust for lily|k30 club|dj aya|club fury/.test(t)) return 'Rock'
  if (/\b(dj|live|band|tour|gig|concert|show|fest|festival|bday|b-day|birthday|anniversary|presents|featuring|feat|w\/)\b/.test(t)) return 'Rock'
  return null
}

function resolveVenue(rawName, street, desc) {
  const key = String(rawName || '').toLowerCase().trim()
  for (const v of Object.values(VENUES)) {
    const vk = v.name.toLowerCase()
    if (key === vk || key.includes(vk.split(' ')[0]) || vk.includes(key)) {
      return { ...v, known: true }
    }
  }
  // Fallback: try to extract a known venue from the description text.
  const blob = `${desc || ''} ${rawName || ''}`.toLowerCase()
  for (const v of Object.values(VENUES)) {
    if (blob.includes(v.name.toLowerCase().split(' ')[0])) {
      return { ...v, known: true }
    }
  }
  return { name: rawName || 'Unknown Venue', street: street || '', locality: 'Helsinki', lat: null, lon: null, known: false }
}

function audienceTag(desc) {
  const t = stripHtml(desc || '')
  const m = t.match(/([Kk]-?18|18\+|aikuisille|käytetty\s*kaikki\s*ikäluokat)/i)
  if (!m) return ''
  const seg = m[0].toLowerCase()
  if (/18/.test(seg) || /k-?18/.test(seg)) return 'K-18'
  if (/aikuis/.test(seg)) return 'Aikuisille'
  return ''
}

async function fetchJson(url, params) {
  const res = await http.get(url, { params })
  return res.data
}

async function fetchText(url) {
  const res = await http.get(url)
  return res.data
}

// ---------------------------------------------------------------------------
// Source: Helsinki Linked Events API (music events, paid + free)
// ---------------------------------------------------------------------------
async function fetchLinkedEvents() {
  const events = []
  const todayStr = TODAY.toISOString().slice(0, 10)
  let url = `${API_BASE}?language=fi&page_size=100&start=${todayStr}&include=location`
  let pages = 0
  while (url && pages < 25) {
    pages++
    let data
    try {
      data = await fetchJson(url)
    } catch (err) {
      console.warn(`Linked Events page ${pages} failed: ${err.message}`)
      break
    }
    for (const ev of data.data || []) {
      const start = parseIso(ev.start_time)
      if (!isFuture(start)) continue
      const name = ((ev.name || {}).fi || (ev.name || {}).en || '').trim()
      if (!name) continue
      const desc = stripHtml(((ev.description || {}).fi || (ev.description || {}).en || ''))
      const genre = inferGenre(name)
      if (!genre || !TARGET_GENRES.has(genre)) continue
      if (EXCLUDED_GENRES.has(genre)) continue
      const loc = ev.location || {}
      const locality = ((loc.address_locality || {}).fi || '').trim() || 'Helsinki'
      const street = ((loc.street_address || {}).fi || '').trim()
      const coords = loc.position && Array.isArray(loc.position.coordinates) ? loc.position.coordinates : null
      const lon = coords ? Number(coords[0]) : null
      const lat = coords ? Number(coords[1]) : null
      const v = resolveVenue(loc.name ? ((loc.name || {}).fi || '') : '', street, desc)
      if (!v.known) continue
      const dist = stationDistance(v.lat, v.lon)
      const price = normalizePrice(((ev.price || {}).fi || (ev.price || {}).en || ''))
      const id = ev['@id'] || `${name}|${start.toISOString().slice(0, 10)}|${v.name}`
      events.push({
        id: slug(`hel-${id}`),
        title: name,
        date: toHelsinkiIso(start),
        location: v.name,
        street: v.street || street,
        region: ['Helsinki', 'Espoo', 'Vantaa'].includes(locality) ? locality : 'Helsinki',
        lat: v.lat != null ? v.lat : lat,
        lon: v.lon != null ? v.lon : lon,
        mainGenre: genre,
        subgenre: '',
        priceEur: price.priceEur,
        isFree: price.isFree,
        priceText: price.priceText,
        payment: price.payment,
        ticketUrl: pick(ev.info_url) || ev['@id'] || '',
        eventUrl: pick(ev.info_url) || `https://tapahtumat.hel.fi/fi/events/${encodeURIComponent(String(id))}/`,
        mapsUrl: v.lat != null && v.lon != null
          ? `https://www.google.com/maps/search/?api=1&query=${v.lat},${v.lon}`
          : `https://www.google.com/maps/search/?api=1&query=Helsinki`,
        audienceTag: audienceTag(desc),
        shortDesc: '',
        tags: [genre],
        stationKm: dist.km,
        stationWalking: dist.walking,
        source: 'Linked Events',
      })
    }
    url = data.meta && data.meta.next ? data.meta.next : null
  }
  console.log(`Linked Events: ${events.length} music events`)
  return events
}

function pick(obj, lang = 'fi') {
  if (!obj) return ''
  return obj[lang] || obj.fi || obj.en || obj.sv || Object.values(obj)[0] || ''
}

// ---------------------------------------------------------------------------
// Source: meteli.net (Finnish music calendar - metal/rock focus)
// ---------------------------------------------------------------------------
async function fetchMeteliNet() {
  const events = []
  try {
    const html = await fetchText('https://www.meteli.net/tapahtumat/')
    for (const block of eventBlocks(html)) {
      const b = parseBlock(block)
      if (!b.title || b.title.length < 3) continue
      const start = parseIso(b.dateText) || parseDateFi(b.dateText)
      if (!isFuture(start)) continue
      const genre = inferGenre(b.title)
      if (!genre || !TARGET_GENRES.has(genre)) continue
      if (EXCLUDED_GENRES.has(genre)) continue
      const v = resolveVenue(b.venue, '', '')
      const dist = stationDistance(v.lat, v.lon)
      const price = normalizePrice('')
      const fullUrl = firstLink(block, 'https://www.meteli.net') || 'https://www.meteli.net/tapahtumat/'
      events.push({
        id: slug(`meteli-${b.title}-${start.toISOString().slice(0, 10)}`),
        title: b.title,
        date: toHelsinkiIso(start),
        location: v.name,
        street: v.street,
        region: 'Helsinki',
        lat: v.lat,
        lon: v.lon,
        mainGenre: genre,
        subgenre: '',
        priceEur: price.priceEur,
        isFree: price.isFree,
        priceText: price.priceText,
        payment: price.payment,
        ticketUrl: fullUrl,
        eventUrl: fullUrl,
        mapsUrl: v.lat != null && v.lon != null
          ? `https://www.google.com/maps/search/?api=1&query=${v.lat},${v.lon}`
          : `https://www.google.com/maps/search/?api=1&query=Helsinki`,
        audienceTag: '',
        shortDesc: '',
        tags: [genre],
        stationKm: dist.km,
        stationWalking: dist.walking,
        source: 'meteli.net',
      })
    }
  } catch (err) {
    console.warn(`meteli.net failed: ${err.message}`)
  }
  console.log(`meteli.net: ${events.length} events`)
  return events
}

function parseDateFi(s) {
  if (!s) return null
  const iso = parseIso(s)
  if (iso) return iso
  // Finnish format: "pe 11.12.2026 / ovet klo 20:00" or "11.12.2026 20:00"
  const m = s.match(/(\d{1,2})\.(\d{1,2})\.(\d{4})/)
  if (m) {
    let hour = 0, min = 0
    const timeMatch = s.match(/(\d{1,2}):(\d{2})/)
    if (timeMatch) {
      hour = Number(timeMatch[1])
      min = Number(timeMatch[2])
    }
    const d = new Date(Date.UTC(Number(m[3]), Number(m[2]) - 1, Number(m[1]), hour, min))
    if (!isNaN(d.getTime())) return d
  }
  return null
}

// ---------------------------------------------------------------------------
// Source: Resident Advisor (techno/electronic, Helsinki)
// ---------------------------------------------------------------------------
async function fetchResidentAdvisor() {
  const events = []
  try {
    const html = await fetchText('https://ra.co/events/finland/helsinki')
    for (const block of eventBlocks(html)) {
      const b = parseBlock(block)
      if (!b.title || b.title.length < 3) continue
      const start = parseIso(b.dateText) || new Date(b.dateText)
      if (!titleOk(b.title) || !isFuture(start)) continue
      const genre = inferGenre(b.title)
      if (genre !== 'Techno' && genre !== 'Electronic') continue
      const v = resolveVenue(b.venue, '', '')
      const dist = stationDistance(v.lat, v.lon)
      const price = normalizePrice('')
      const fullUrl = firstLink(block, 'https://ra.co') || 'https://ra.co/events/finland/helsinki'
      events.push({
        id: slug(`ra-${b.title}-${start.toISOString().slice(0, 10)}`),
        title: b.title,
        date: toHelsinkiIso(start),
        location: v.name,
        street: v.street,
        region: 'Helsinki',
        lat: v.lat,
        lon: v.lon,
        mainGenre: genre,
        subgenre: '',
        priceEur: price.priceEur,
        isFree: price.isFree,
        priceText: price.priceText,
        payment: price.payment,
        ticketUrl: fullUrl,
        eventUrl: fullUrl,
        mapsUrl: v.lat != null && v.lon != null
          ? `https://www.google.com/maps/search/?api=1&query=${v.lat},${v.lon}`
          : `https://www.google.com/maps/search/?api=1&query=Helsinki`,
        audienceTag: 'K-18',
        shortDesc: '',
        tags: [genre],
        stationKm: dist.km,
        stationWalking: dist.walking,
        source: 'Resident Advisor',
      })
    }
  } catch (err) {
    console.warn(`Resident Advisor failed: ${err.message}`)
  }
  console.log(`Resident Advisor: ${events.length} events`)
  return events
}

function titleOk(t) {
  return Boolean(t && t.length >= 3 && !/^(home|login|search|events|festivals|club|artist)$/i.test(t.trim()))
}

// ---------------------------------------------------------------------------
// Source: direct venue scrapers (Kaiku, Post Bar, Ääniwalli, On the Rocks)
// ---------------------------------------------------------------------------
async function fetchVenueEvents(key, url) {
  const events = []
  try {
    const html = await fetchText(url)
    for (const block of eventBlocks(html)) {
      let b
      if (key === 'postbar') {
        b = parsePostBarBlock(block, url)
      } else if (key === 'kaiku') {
        b = parseKaikuBlock(block, url)
      } else if (key === 'ontherocks') {
        b = parseOnTheRocksBlock(block, url)
      } else {
        b = parseBlock(block)
      }
      if (!b || !b.title || b.title.length < 3) continue
      const start = parseIso(b.dateText) || parseDateFi(b.dateText) || new Date(b.dateText)
      if (!isFuture(start)) continue
      let genre = b.genre || inferGenre(b.title)
      if (key === 'kaiku' && !genre) genre = 'Techno'
      if (key === 'postbar' && !genre) genre = 'Techno'
      if (!genre || !TARGET_GENRES.has(genre)) continue
      if (EXCLUDED_GENRES.has(genre)) continue
      const v = resolveVenue(b.venue || key, '', '')
      const dist = stationDistance(v.lat, v.lon)
      const price = normalizePrice('')
      const fullUrl = firstLink(block, url) || url
      events.push({
        id: slug(`venue-${key}-${b.title}-${start.toISOString().slice(0, 10)}`),
        title: b.title,
        date: toHelsinkiIso(start),
        location: v.name,
        street: v.street,
        region: 'Helsinki',
        lat: v.lat,
        lon: v.lon,
        mainGenre: genre,
        subgenre: '',
        priceEur: price.priceEur,
        isFree: price.isFree,
        priceText: price.priceText,
        payment: price.payment,
        ticketUrl: fullUrl,
        eventUrl: fullUrl,
        mapsUrl: v.lat != null && v.lon != null
          ? `https://www.google.com/maps/search/?api=1&query=${v.lat},${v.lon}`
          : `https://www.google.com/maps/search/?api=1&query=Helsinki`,
        audienceTag: 'K-18',
        shortDesc: '',
        tags: [genre],
        stationKm: dist.km,
        stationWalking: dist.walking,
        source: key,
      })
    }
  } catch (err) {
    console.warn(`${key} venue scrape failed: ${err.message}`)
  }
  console.log(`${key}: ${events.length} events`)
  return events
}

async function fetchVenueScrapers() {
  const all = []
  const venueDefs = [
    { key: 'kaiku', url: 'https://clubkaiku.fi/' },
    { key: 'postbar', url: 'https://www.postbar.fi/' },
    { key: 'ontherocks', url: 'https://www.rocks.fi/tapahtumat/' },
  ]
  for (const def of venueDefs) {
    const evs = await fetchVenueEvents(def.key, def.url)
    all.push(...evs)
  }
  // Ääniwalli is JS-rendered (Astro), fetch individual event pages
  const aaniwalliEvents = await fetchAaniwalliEvents()
  all.push(...aaniwalliEvents)
  return all
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------

function nextUpdateIso() {
  const now = new Date()
  const helParts = new Intl.DateTimeFormat('en-CA', {
    timeZone: 'Europe/Helsinki',
    year: 'numeric', month: '2-digit', day: '2-digit',
    hour: '2-digit', minute: '2-digit',
    hour12: false,
  }).formatToParts(now)
  const o = Object.fromEntries(helParts.map((p) => [p.type, p.value]))
  const h = Number(o.hour)
  const dateStr = `${o.year}-${o.month}-${o.day}`
  let targetHour
  if (h < 6) targetHour = 6
  else if (h < 19) targetHour = 19
  else targetHour = 30

  if (targetHour === 30) {
    const t = new Date(Date.now() + 24 * 3600 * 1000)
    const tp = Object.fromEntries(
      new Intl.DateTimeFormat('en-CA', {
        timeZone: 'Europe/Helsinki',
        year: 'numeric', month: '2-digit', day: '2-digit',
      }).formatToParts(t).map((x) => [x.type, x.value])
    )
    return `${tp.year}-${tp.month}-${tp.day}T06:00:00+03:00`
  }
  return `${dateStr}T${String(targetHour).padStart(2, '0')}:00:00+03:00`
}

async function run() {
  const sources = await Promise.allSettled([
    fetchLinkedEvents(),
    fetchMeteliNet(),
    fetchResidentAdvisor(),
    fetchVenueScrapers(),
  ])

  let scraped = []
  for (const s of sources) {
    if (s.status === 'fulfilled') scraped.push(...s.value)
    else console.warn(`Source failed: ${s.reason?.message || s.reason}`)
  }

  // For events at known music venues with no inferred genre, default to Rock.
  for (const e of scraped) {
    if (!e.mainGenre && e.location && Object.values(VENUES).some((v) => v.name.toLowerCase() === e.location.toLowerCase())) {
      e.mainGenre = 'Rock'
      e.tags = ['Rock']
    }
  }

  // Dedup scraped by (title, date, venue) - same-day different events at one venue both survive.
  const seen = new Set()
  const deduped = []
  
  // Filter out non-music events from all scraped sources
  const nonMusicRe = /puurojuhla|kahvila|brunch|lounas|iltapäivä|aamupala|kahvipöytä|pöytä|syöpä|terveys|neuvo|ohjaus|ryhmä|kierto|kierros|kierros|kierros|kierros|lasten|kids|junior|perhe|family|luento|lecture|seminaari|workshop|jooga|yoga|teatteri|theater|näytelmä|elokuva|kino|cinema|meditaatio|mindfulness|jumppa|liikunta|urheilu|messut|expo|markkinat|kirjasto|library|satutunti|askartelu|peli|turnaus|kilpailu|kurssi|koulutus|opetus|luonto|retki|kävely|opastettu|näyttely|exhibition|galleria|taide|pop-up|myyjäiset|kirppis|ruoka|food|ravintola|kahvi|olut|beer|viini|wine|panimo|brewery|risteily|cruise|laiva|boat|ferry|sauna|uima|uinti|kuntosali|gym|hiihto|luistelu|jumppa|jumala|seurakunta|kirkko|church|messu|ehtoollinen|risti|siunaus|kaste|häät|risteys|risteily|joulu|christmas|xmas|joulukuu| joulukuu|jul|dec|advent|adventti|pikkujoulu|pikku-joulu|luci|lucia|santa|joulupukki|perhe|family|kids|junior|workshop|työpaja|workshop|retreat|retreat|meditation|jooga|yoga|wellness|terveys|health|expo|messut|fair|kirppis|market|tori|myynti|sale|myyjäiset|flea|kirppis|book|kirja|library|kirjasto|museum|museo|exhibition|näyttely|art|taide|gallery|galleria|design|fashion|muoti|clothing|vaate|food|ruoka|restaurant|ravintola|cafe|kahvila|bar|pub|baari|drink|juoma|alcohol|alkoholi|beer|olut|wine|viini|cocktail|cocktail|party|fest|festivaali|festival|jazz|jazz|blues|blues|folk|folk|world|maailma|ethnic|etninen|cultural|kulttuuri|heritage|perinne|tradition|history|historia|lecture|luento|talk|puhe|seminar|seminaari|workshop|työpaja|course|kurssi|training|koulutus|education|kasvatus|parenting|vanhempain|child|lasten|kid|junior|baby|vauva|toddler|taapero|senior|senior|elderly|vanhus|retirement|eläke|pension|care|hoiva|nursing|hoitokoti|hospital|sairaala|clinic|klinikka|therapy|terapia|counseling|neuvonta|support|tuki|group|ryhmä|community|yhteisö|club|kerho|association|yhdistys|organization|järjestö|ngo|volunteer|vapaaehtoinen|charity|hyvinvoint|fundraiser|keräys|donation|lahjoitus|gift|lahja|auction|huuto|raffle|arvonta|bingo|bingo|game|peli|play|leikki|sport|urheilu|exercise|liikunta|fitness|fitness|gym|kuntosali|running|juoksu|walking|kävely|hiking|retki|cycling|pyöräily|swim|uinti|sauna|sauna|spa|spa|wellness|wellness|relax|rentout|massage|hieronta|beauty|kauneus|hair|hiukset|nail|kynnet|makeup|meikki|fashion|muoti|style|tyyli|shopping|shopping|store|kauppa|market|tori|online|verkkokauppa|ecommerce|delivery|toimitus|shipping|kuljetus|logistics|logistiikka|transport|kuljetus|travel|matka|trip|retki|tour|kierros|vacation|loma|holiday|vapaa|weekend|viikonloppu|getaway|pakola|escape|pakeneminen|adventure|seikkailu|outdoor|ulkona|nature|luonto|park|puisto|forest|metsä|beach|ranta|lake|järvi|sea|meri|mountain|vuori|hill|mäki|camp|camp|tent|teltta|caravan|karavaani|rv|rv|motorhome|autotalli|van|pakettiauto|bike|polkupyörä|scooter|scooter|skate|skateboard|surf|surf|ski|hiihto|snowboard|lumilauta|ice|lasku|skate|luistelu|sled|kelkka|sledding|kelkkailu|snow|lumi|winter|talvi|spring|kevät|summer|kesä|autumn|syksy|season|kausi|month|kuukausi|week|viikko|day|päivä|hour|tunti|minute|minuutti|second|sekunti|time|aika|date|päivämäärä|calendar|kalenteri|schedule|aikataulu|agenda|agenda|planner|suunnitelma|organizer|järjestäjä|promoter|promootteri|venue|paikka|location|sijainti|place|paikka|space|tila|hall|sali|room|huone|auditorium|auditorio|theater|teatteri|cinema|kino|movie|elokuva|film|elokuva|concert|keikka|gig|keikka|show|esitys|performance|esiintyminen|act|esiintyjä|artist|artist|musician|muusikko|band|yhtye|orchestra|orkesteri|choir|kuoro|singer|laulaja|vocalist|vokaalisti|instrumentalist|soitin|composer|säveltäjä|songwriter|säveltäjä|lyricist|tekstinkirjoittaja|producer|tuottaja|dj|dj|deejay|deejay|mixer|miksaus|remix|remix|set|set|playlist|soittolista|vinyl|vinyyl|record|levy|cd|cd|tape|teippi|cassette|cassetti|digital|digitaalinen|streaming|striimaaminen|live|laitteisto|equipment|väline|gear|gear|sound|ääni|audio|audiio|acoustic|akustinen|electric|sähköinen|amplified|vahvistettu|mic|mikrofoni|speaker|kaiutin|amp|vahvistin|pa|pa|monitor|monitorio|in-ear|in-ear|headphone|kuuloke|earphone|korvaan|wireless|langaton|bluetooth|bluetooth|wifi|wifi|internet|internetti|online|verkkokauppa|web|verkkosivu|website|verkkosivu|app|sovellus|mobile|mobiili|phone|puhelin|tablet|tabletti|laptop|läppäri|computer|tietokone|desktop|pöytäkone|server|palvelin|cloud|pilvi|data|data|database|tietokanta|api|api|endpoint|endpoint|interface|rajapinta|ui|ui|ux|ux|design|suunnittelu|graphic|graafinen|visual|visuaalinen|brand|brändi|logo|logo|marketing|markkinointi|advertising|mainonta|pr|pr|media|media|press|lehti|magazine|lehti|newspaper|sanomalehti|tv|tv|radio|radio|podcast|podcast|video|video|film|elokuva|documentary|dokumentti|series|sarja|episode|jakso|season|kausi|stream|striimi|broadcast|lähetys|live|laitteisto|event|tapahtuma|event|tapahtuma|happening|tapahtuma|occasion|tilaisuus|meeting|kokous|conference|konferenssi|summit|summit|symposium|symposium|panel|panel|discussion|keskustelu|debate|keskustelu|forum|foorumi|workshop|työpaja|seminar|seminaari|lecture|luento|talk|puhe|presentation|esitys|demo|demo|prototype|prototyyppi|pitch|pitch|investor|sijoittaja|startup|startup|entrepreneur|yrittäjä|business|bisnes|company|yritys|corporation|yritys|enterprise|yritys|organization|järjestö|ngo|nonprofit|säätiö|foundation|säätiö|charity|hyvinvoint|volunteer|vapaaehtoinen|donation|lahjoitus|fundraiser|keräys|grant|avustus|scholarship|stipendi|award|palkinto|prize|palkinto|competition|kilpailu|contest|kilpailu|challenge|haaste|hackathon|hackathon|game jam|game jam|game|peli|esports|esports|gaming|pelailu|streamer|striimaaja|content creator|sisällöntuottaja|influencer|vaikuttaja|blogger|bloggaaja|vlogger|vloggaaja|youtuber|youtuber|tiktoker|tiktoker|instagrammer|instagrammer|social media|sosiaalinen media|marketing|markkinointi|advertising|mainonta|brand|brändi|ambassador|suurlähettiläs|partner|kumppani|sponsor|sponsori|collaboration|yhteistyö|partnership|kumppanuus|network|verkosto|community|yhteisö|audience|yleisö|fan|fani|follower|seuraaja|subscriber|tilaaja|member|jäsen|user|käyttäjä|customer|asiakas|client|asiakas|buyer|ostaja|seller|myyjä|merchant|kauppias|vendor|toimittaja|supplier|toimittaja|manufacturer|valmistaja|producer|tuottaja|distributor|jakelija|retailer|vähittäiskauppa|wholesale|tukkukauppa|import|tuonti|export|vienti|trade|kauppa|commerce|kauppa|economy|talous|finance|rahoitus|bank|pankki|investment|sijoitus|stock|osake|bond|vähyriä|fund|rahasto|insurance|vakuutus|loan|laina|mortgage|kiintolaina|credit|luotto|debt|velka|interest|kor|tax|vero|revenue|tulo|profit|voitto|loss|tappio|expense|meno|budget|budjetti|accounting|kirjanpito|audit|tilintarkastus|legal|laki|law|laki|regulation|sääntö|policy|politiikka|compliance|compliance|ethics|etiikka|governance|hallinto|risk|riski|security|turvallisuus|privacy|yksityisyys|data|tieto|gdpr|gdpr|cookie|cookie|consent|suostumus|terms|ehdot|conditions|ehdot|license|lisenssi|copyright|tekijänoikeus|trademark|tavaramerkki|patent|patentti|intellectual property|älykkyys|innovation|innovaatio|research|tutkimus|development|kehitys|r&d|r&d|science|tiede|technology|tekniikka|engineering|insinööritiede|ai|ai|ml|ml|machine learning|koneoppiminen|deep learning|syväoppiminen|neural network|verkkokartta|nlp|nlp|computer vision|tietokoneen näkö|robotics|robotikka|automation|automaatio|iot|iot|blockchain|blockchain|crypto|krypto|bitcoin|bitcoin|ethereum|ethereum|nft|nft|web3|web3|metaverse|metaversum|vr|vr|ar|ar|mr|mr|xr|xr|3d|3d|modeling|mallinnus|rendering|renderöinti|animation|animaatio|simulation|simulaatio|virtual|virtuaalinen|augmented|laajennettu|mixed|sekoitettu|extended|laajennettu|reality|todellisuus|immersive|immersiivinen|interactive|interaktiivinen|experience|kokemus|user experience|käyttökokemus|ui|ui|ux|ux|design|suunnittelu|prototyping|prototyyppaus|testing|testaus|qa|qa|quality assurance|laadunvarmistus|deployment|jakelu|release|julkaisu|ci|ci|cd|cd|devops|devops|agile|agile|scrum|scrum|kanban|kanban|waterfall|vesiputous|sprint|sprint|backlog|backlog|standup|standup|retrospective|retrospektiivi|planning|suunnittelu|review|arviointi|demo|demo|stakeholder|sidosryhmä|product|tuote|project|projekti|program|ohjelma|portfolio|portfoljo|roadmap|tie|milestone|maailmanpylväs|deadline|kuittaus|estimate|arvio|velocity|nopeus|burndown|burndown|burnup|burnup|kanban|kanban|board|board|card|card|task|tehtävä|issue|ongelma|bug|bug|feature|ominaisuus|epic|epic|story|tarina|user story|käyttäjätarina|acceptance criteria|hyväksymisehdot|definition of done|valmis-määritelmä|done|valmis|ready|valmis|blocked|estänyt|impediment|este|risk|riski|assumption|oletus|dependency|riippuvuus|constraint|rajoite|scope|laajuus|requirements|vaatimukset|specification|spec|spec|architecture|arkkitehtuuri|system|järjestelmä|infrastructure|infrastruktuuri|platform|alusta|cloud|pilvi|aws|aws|azure|azure|gcp|gcp|kubernetes|kubernetes|docker|docker|container|kontti|microservices|mikropalvelut|serverless|serverless|api|api|rest|rest|graphql|graphql|grpc|grpc|message queue|viestijono|event driven|tapahtumapohjainen|event sourcing|tapahtumalähde|cqrs|cqrs|domain driven design|aluepohjainen suunnittelu|ddd|ddd|clean architecture|puhdas arkkitehtuuri|hexagonal architecture|kuusikulmainen arkkitehtuuri|onion architecture|sipuliarkkitehtuuri|modular|modulaarinen|monolith|monolitti|soa|soa|integration|integraatio|interoperability|yhteistoimivuus|middleware|väliohjelmisto|message broker|viestinvälittäjä|event bus|tapahtumabussi|service mesh|palveluverkko|observability|havaittavuus|monitoring|valvonta|logging|kirjaus|tracing|jäljitys|metrics|mitarit|alerting|hälytys|incident|poikkeama|on-call|on-call|pagerduty|pagerduty|opsgenie|opsgenie|datadog|datadog|new relic|new relic|prometheus|prometheus|grafana|grafana|elk|elk|splunk|splunk|sumo logic|sumo logic|logstash|logstash|filebeat|filebeat|metricbeat|metricbeat|heartbeat|heartbeat|audit|audit|compliance|compliance|security|turvallisuus|vulnerability|haavoittuvuus|penetration testing|hyökkäystestaus|pentest|pentest|red team|red team|blue team|blue team|purple team|purple team|threat modeling|uhkamallinnus|risk assessment|riskiarviointi|compliance|compliance|audit|audit|governance|hallinto|policy|politiikka|standard|standard|framework|kehys|best practice|paras käytäntö|guideline|ohje|checklist|checklista|runbook|runbook|playbook|playbook|sop|sop|documentation|dokumentaatio|wiki|wiki|knowledge base|tietokanta|confluence|confluence|notion|notion|jira|jira|trello|trello|asana|asana|monday|monday|clickup|clickup|linear|linear|github|github|gitlab|gitlab|bitbucket|bitbucket|ci|ci|cd|cd|pipeline|putkisto|build|rakennus|deploy|jakelu|release|julkaisu|artifact|artefakti|package|paketti|dependency|riippuvuus|library|kirjasto|framework|kehys|tool|työkalu|utility|apuohjelma|cli|cli|gui|gui|api|api|sdk|sdk|ide|ide|editor|editor|vscode|vscode|vim|vim|emacs|emacs|terminal|terminaali|shell|shell|bash|bash|zsh|zsh|fish|fish|powershell|powershell|cmd|cmd|command line|komentorivi|script|skripti|automation|automaatio|task runner|tehtäväajuri|make|make|cmake|cmake|gradle|gradle|maven|maven|npm|npm|yarn|yarn|pnpm|pnpm|pip|pip|poetry|poetry|cargo|cargo|go|go|rust|rust|java|java|kotlin|kotlin|scala|scala|python|python|javascript|javascript|typescript|typescript|c|c|c++|c++|c#|c#|swift|swift|objc|objc|php|php|ruby|ruby|perl|perl|lua|lua|r|r|matlab|matlab|julia|julia|dart|dart|flutter|flutter|react|react|vue|vue|angular|angular|svelte|svelte|solid|solid|next|next|nuxt|nuxt|astro|astro|remix|remix|gatsby|gatsby|eleventy|eleventy|hugo|hugo|jekyll|jekyll|wordpress|wordpress|drupal|drupal|joomla|joomla|magento|magento|shopify|shopify|woocommerce|woocommerce|prestashop|prestashop|opencart|opencart|salesforce|salesforce|hubspot|hubspot|marketo|marketo|pardot|pardot|mailchimp|mailchimp|sendgrid|sendgrid|twilio|twilio|stripe|stripe|paypal|paypal|square|square|adyen|adyen|braintree|braintree|authorize.net|authorize.net|worldpay|worldpay|klarna|klarna|affirm|affirm|afterpay|afterpay|sezzle|sezzle|zip|zip|apple pay|apple pay|google pay|google pay|samsung pay|samsung pay|amazon pay|amazon pay|cryptocurrency|kryptovaluutta|bitcoin|bitcoin|ethereum|ethereum|litecoin|litecoin|ripple|ripple|bitcoin cash|bitcoin cash|cardano|cardano|polkadot|polkadot|solana|solana|avalanche|avalanche|polygon|polygon|binance|binance|coinbase|coinbase|kraken|kraken|ftx|ftx|bybit|bybit|kucoin|kucoin|gate.io|gate.io|okx|okx|huobi|huobi|mexc|mexc|bitget|bitget|bingx|bingx|phemex|phemex|bitmart|bitmart|lbank|lbank|coincheck|coincheck|bitflyer|bitflyer|zaif|zaif|coinbase pro|coinbase pro|kraken pro|kraken pro|binance futures|binance futures|bybit futures|bybit futures|okx futures|okx futures|deribit|deribit|bitmex|bitmex|okex|okex|huobi futures|huobi futures|ftx futures|ftx futures|bybit spot|bybit spot|kucoin spot|kucoin spot|gate.io spot|gate.io spot|okx spot|okx spot|huobi spot|huobi spot|mexc spot|mexc spot|bitget spot|bitget spot|bingx spot|bingx spot|phemex spot|phemex spot|bitmart spot|bitmart spot|lbank spot|lbank spot|coincheck spot|coincheck spot|bitflyer spot|bitflyer spot|zaif spot|zaif spot|defi|defi|dex|dex|amm|amm|yield farming|tuottoviljely|staking|staking|lending|lainaaminen|borrowing|lainaaminen|liquidity|likviditeetti|pool|pool|farm|farmi|vault|vault|strategy|strategia|governance|hallinto|token|token|coin|kolikko|stablecoin|stabiilikolikko|usdt|usdt|usdc|usdc|busd|busd|dai|dai|frax|frax|lusd|lusd|fei|fei|mim|mim|ust|ust|terra|luna|luna|ustc|ustc|lunc|lunc|anchor|anchor|mirror|mirror|spectrum|spectrum|prism|prism|astroport|astroport|terraswap|terraswap|loop|loop|anchor earn|anchor earn|anchor borrow|anchor borrow|anchor governance|anchor governance|anc|anc|mir|mir|masset|masset|ust|ust|luna|terra|luna|terra|columbus|columbus|columbus-5|columbus-5|columbus-4|columbus-4|columbus-3|columbus-3|columbus-2|columbus-2|columbus-1|columbus-1|osmosis|osmosis|juno|juno|evmos|evmos|kava|kava|injective|injective|celestia|celestia|dymension|dymension|berachain|berachain|monad|monad|eclipse|eclipse|movement|movement|aptos|aptos|sui|sui|sei|sei|fuel|fuel|modular|modulaarinen|rollup|rollup|optimism|optimism|arbitrum|arbitrum|base|base|linea|linea|scroll|scroll|zksync|zksync|starknet|starknet|polygon|polygon|polygon zkevm|polygon zkevm|polygon miden|polygon miden|polygon avail|polygon avail|polygon nightfall|polygon nightfall|polygon zero|polygon zero|polygon hermez|polygon hermez|polygon|polygon|matic|matic|eth|eth|ethereum|ethereum|eth2|eth2|eth1|eth1|beacon chain|valokuitu|beacon chain|validator|validaattori|staking|staking|slashing|slashing|epoch|epokki|slot|slot|attestation|attestointi|proposer|ehdottaja|committee|komitea|shard|shard|crosslink|ristilinkitys|finality|lopullisuus|consensus|konsensus|proof of stake|omistusosuus|proof of work|työosuus|mining|kaivostyö|hash|hash|block|lohko|transaction|transaktio|gas|kaasu|fee|maksu|nonce|nonce|mempool|mempool|pending|odottava|confirmed|vahvistettu|reorg|reorg|fork|haara|chain|ketju|mainnet|mainnet|testnet|testnet|devnet|devnet|localnet|localnet|genesis|genesis|block height|lohkon korkeus|timestamp|aikaleima|unix|unix|iso|iso|utc|utc|timezone|vyöhyke|datetime|päiväys ja aika|date|päivämäärä|time|aika|duration|kesto|interval|väli|range|alue|start|aloitus|end|lopetus|begin|alku|finish|loppu|period|jakso|cycle|sykkeli|frequency|taajuus|rate|nopeus|speed|nopeus|velocity|nopeus|acceleration|kiihtyvyys|force|voima|mass|massa|energy|energia|power|teho|work|työ|heat|lämpö|temperature|lämpötila|pressure|paine|volume|tilavuus|density|tiheys|area|ala|perimeter|piiri|circumference|ympärysmitta|angle|kulma|radian|radiaani|degree|aste|vector|vektori|matrix|matriisi|determinant|determinantti|eigenvalue|ominaisarvo|eigenvector|ominaisvektori|linear algebra|lineaarialgebra|calculus|differentiaali- ja integraalilaskenta|derivative|derivaatta|integral|integraali|limit|raja|series|sarja|sequence|jono|convergence|suppeneuminen|divergence|hajaantuminen|function|funktio|domain|alue|range|arvoalue|continuity|jatkuvuus|differentiability|differentioituvuus|optimization|optimointi|maximum|maksimi|minimum|minimi|critical point|kriittinen piste|stationary point|pysähtymispiste|inflection point|kaarteenvaihtopiste|concavity|kupernuus|asymptote|asymptootti|graph|graafi|plot|piirros|chart|kaavio|diagram|kaavio|visualization|visualisointi|data|tieto|statistics|tilasto|probability|todennäköisyys|distribution|jakauma|random|satunnainen|variable|muuttuja|parameter|parametri|sample|otanta|population|populaatio|mean|keskiarvo|median|mediaani|mode|moodi|variance|varianssi|standard deviation|keskihajonta|correlation|korrelaatio|causation|syyn seuraus|regression|regressio|hypothesis|hypoteesi|test|testi|p-value|p-arvo|significance|merkittävyys|confidence interval|luottamusväli|bayesian|bayesilainen|frequentist|frekventisti|monte carlo|monte carlo|simulation|simulaatio|markov chain|markovin ketju|markov|markov|state|tila|transition|siirtymä|probability|todennäköisyys|steady state|vakiotila|ergodic|ergodinen|stationary|statooninen|reversible|kääntyvä|detailed balance|yksityiskohtainen tasapaino|markov property|markovin ominaisuus|memoryless|muistiton|time-homogeneous|aika-invariantti|time-inhomogeneous|aika-ei-invariantti|discrete|diskreetti|continuous|jatkuva|state space|tila-avaruus|action|toiminto|reward|palkinto|policy|politiikka|value function|arvofunktio|q-function|q-funktio|bellman equation|bellmanin yhtälö|dynamic programming|dynaaminen ohjelmointi|reinforcement learning|vahvistusoppiminen|supervised learning|valvottu oppiminen|unsupervised learning|valvottamaton oppiminen|semi-supervised learning|puolipuoli valvottu oppiminen|transfer learning|siirtooppiminen|multi-task learning|monitehtäväoppiminen|meta learning|metaoppiminen|few-shot learning|muutama-oppiminen|zero-shot learning|nolla-oppiminen|one-shot learning|yksi-oppiminen|active learning|aktiivinen oppiminen|curriculum learning|opetusohjelmaoppiminen|self-supervised learning|itsesuunattu oppiminen|contrastive learning|kontrastioppiminen|generative|generatiivinen|discriminative|diskriminatiivinen|autoencoder|autoenkooderi|variational autoencoder|variatiivinen autoenkooderi|vae|vae|gan|gan|diffusion model|diffuusio-malli|score-based|pistepohjainen|energy-based|energiapohjainen|normalizing flow|normalisoiva virta|flow-based|virtapohjainen|transformer|transformeri|attention|huomio|self-attention|itsetietoisuus|multi-head attention|monipään huomio|positional encoding|positiivinen koodaus|feedforward|syöttö eteenpäin|layer normalization|kerroksen normalisointi|residual connection|jäämäyhteys|dropout|dropout|label smoothing|merkinnän tasoitus|learning rate|oppimisnopeus|optimizer|optimoija|adam|adam|sgd|sgd|momentum|momentum|weight decay|painon hajoaminen|batch size|koko|batch|koko|epoch|epokki|iteration|iteraatio|step|askel|gradient|gradientti|backpropagation|taaksepäin virta|chain rule|ketjusääntö|automatic differentiation|automaattinen differentiointi|computational graph|laskentagraafi|tensor|tensori|scalar|skalaari|vector|vektori|matrix|matriisi|rank|ranga|shape|muoto|dimension|dimensio|axis|akseli|broadcasting|broadcasting|indexing|indeksointi|slicing|viipale|reshaping|muotoilu|transpose|transposoitu|concatenation|ketjutus|stack|pinon|split|jako|tile|laatta|repeat|toisto|where|missä|mask|maski|gather|koonti|scatter|hajotus|top-k|top-k|top-p|top-p|sampling|otanta|beam search|kaidehaku|greedy|ahne|temperature|lämpötila|top-p|top-p|top-k|top-k|nucleus sampling|ydinotanta|typical sampling|tyypillinen otanta|contrastive search|kontrastietsi|diverse beam search|monimuotoinen kaidehaku|constrained decoding|rajoitettu dekoodaus|forced decoding|pakotettu dekoodaus|teacher forcing|opettajan pakotus|scheduled sampling|ajoitettu otanta|curriculum learning|opetusohjelmaoppiminen|label smoothing|merkinnän tasoitus|knowledge distillation|tieton tiivistys|model compression|mallin pakkaaminen|pruning|leikkaus|quantization|kwanttisointi|distillation|tiivistys|ensemble|ensemble|bagging|bagging|boosting|boosting|stacking|pinottelu|voting|äänestys|blending|sekoittelu|meta-learner|metaoppija|base learner|perusoppija|diversity|monimuotoisuus|bias|epäsuora|variance|varianssi|trade-off|vaihtokauppa|overfitting|ylioppiminen|underfitting|aliooppiminen|regularization|säännöllistäminen|l1|l1|l2|l2|elastic net|elastinen verkko|dropout|dropout|batch normalization|kansion normalisointi|layer normalization|kerroksen normalisointi|group normalization|ryhmän normalisointi|instance normalization|ilmentymän normalisointi|weight standardization|painon standardisointi|spectral normalization|spektrinen normalisointi|weight normalization|painon normalisointi|activation|aktivaatio|relu|relu|leaky relu|vuoto relu|prelu|prelu|elu|elu|selu|selu|gelu|gelu|swish|swish|mish|mish|tanh|tanh|sigmoid|sigmoid|softmax|softmax|logits|logitit|cross entropy|risti entropia|binary cross entropy|binääri risti entropia|categorical cross entropy|kategorinen risti entropia|sparse|harava|dense|tiivis|embedding|upotus|one-hot|yksi-kuuma|label encoding|merkintä koodaus|ordinal|ordinaalinen|target encoding|kohde koodaus|feature engineering|ominaisuus-suunnittelu|feature selection|ominaisuuden valinta|dimensionality reduction|dimensioiden reduktio|pca|pca|tsne|tsne|umap|umap|lda|lda|ica|ica|nca|nca|manifold learning|manyfold-oppiminen|autoencoder|autoenkooderi|clustering|klusterointi|k-means|k-keskipiste|hierarchical|hierarkkinen|dbscan|dbscan|optics|optics|mean shift|keskiarvon siirto|affinity propagation|affiniteetin leviäminen|spectral clustering|spektrinen klusterointi|gaussian mixture|gaussinen seos|k-nearest neighbors|k-lähimmät naapurit|knn|knn|decision tree|päätöspuu|random forest|satunnainen metsä|gradient boosting|gradientin vahvistaminen|xgboost|xgboost|lightgbm|lightgbm|catboost|catboost|svm|svm|kernel|ydin|linear regression|lineaarinen regressio|logistic regression|logistinen regressio|ridge regression|reuna regressio|lasso|lasso|elastic net|elastinen verkko|bayesian regression|bayesilainen regressio|quantile regression|kvantiiliregressio|robust regression|robusti regressio|time series|aikasarja|arima|arima|sarima|sarima|prophet|prophet|ets|ets|exponential smoothing|eksponentiaalinen tasoitus|holt-winters|holt-winters|seasonal decomposition|kausittainen hajotus|stationarity|statoonisuus|unit root|yksikköjuuri|cointegration|kointegraatio|granger causality|grangerin syyn seuraus|var|var|vecm|vecm|arch|arch|garch|garch|stochastic volatility|stokastinen volatiliteetti|realized volatility|realisoitu volatiliteetti|implied volatility|implisoitu volatiliteetti|option|optio|call|call|put|put|strike|lyönti|expiry|vanhentuminen|greeks|kreikkalaiset|delta|delta|gamma|gamma|theta|theta|vega|vega|rho|rho|implied volatility|implisoitu volatiliteetti|volatility smile|volatiliteettihymy|volatility skew|volatiliteettikalle|term structure|termin rakenne|forward|forward|future|futures|swap|swap|forward rate agreement|forward rate agreement|fra|fra|interest rate swap|koron vaihto|currency swap|valuutan vaihto|credit default swap|luoton oletus vaihto|cds|cds|total return swap|kokonais-tuotto-vaihto|equity swap|omaisuus-vaihto|commodity swap|raaka-aine-vaihto|variance swap|varianssi-vaihto|correlation swap|korrelaatio-vaihto|asset swap|varasto-vaihto|option on swap|optio vaihdolla|swaption|swaption|cap|cap|floor|floor|collar|kaulakorva|barrier|este|binary|binääri|digital|digitaalinen|asian|aasialainen|lookback|katsominen taaksepäin|russian|venäläinen|american|amerikkalainen|european|eurooppalainen|bermudan|bermudan|exotic|eksotiikki|structured|rakenteellinen|note|note|certificate|varmenne|warrant|valtuutus|convertible|muuntuva|exchangeable|vaihdettava|mandatory|pakollinen|contingent|ehdollinen|perpetual|ikuinen|callable|soittava|puttable|panoitettava|extendable|pidentettävä|retractable|viedettävä|sinking fund|sijoitusrahasto|amortizing|amortisoitu|zero coupon|nolla kupongi|deep discount|syvä alennus|premium|premium|discount|alennus|par|par|yield|tuotto|current yield|nykyinen tuotto|yield to maturity|tuotto vanhentumiseen|yield to call|tuotto soittamiseen|yield to put|tuotto panoittamiseen|yield to worst|tuotto huonoimpaan|duration|kesto|modified duration|muokattu kesto|convexity|kupernuus|spread|leviäminen|z-spread|z-leviäminen|oas|oas|g-spread|g-leviäminen|i-spread|i-leviäminen|benchmark|vertailukohta|treasury|valtio|corporate|yritys|municipal|kunnallinen|agency|virasto|supranational|supranational|covered|peitetty|mortgage-backed|kiintolaina-perustuva|asset-backed|varasto-perustuva|cmbs|cmbs|rmbs|rmbs|abs|abs|cdos|cdos|clo|clo|prime|prime|subprime|subprime|alt-a|alt-a|jumbo|jumbo|conforming|mukaava|non-conforming|ei-mukaava|fha|fha|va|va|usda|usda|portfolio|portfoljo|allocation|allokaatio|diversification|diversifiointi|rebalancing|uudelleen tasaus|risk parity|riskin tasapaino|minimum variance|minimi varianssi|maximum sharpe|maksimi sharpe|efficient frontier|tehokas reuna|capital market|pääomamarkkina|asset pricing|varaston hinta|capm|capm|beta|beeta|alpha|alfa|market risk|markkinariski|systematic risk|systemaariski|idiosyncratic risk|idio-synkraattinen riski|factor|tekijä|fama-french|fama-french|carhart|carhart|q-factor|q-tekijä|anomaly|anomalia|value|arvo|size|koko|momentum|momentum|quality|laatu|investment|sijoitus|low volatility|matala volatiliteetti|high dividend|suuri osinko|multi-factor|moni-tekijä|smart beta|älykäs beeta|esg|esg|sustainable|kestävä|impact|vaikutus|green|vihreä|climate|ilmasto|carbon|hiili|transition|siirtymä|taxonomy|taksonomia|sfdr|sfdr|tcfd|tcfd|pcaf|pcaf|net zero|nettonolla|decarbonization|hiilisidonnaisuuden vähentäminen|renewable|uusiutuva|energy|energia|solar|aurinko|wind|tuuli|hydro|vesi|geothermal|geoterminen|biomass|biomassa|nuclear|ydin|hydrogen|vety|battery|akku|storage|varasto|grid|verkko|smart grid|älyverkko|microgrid|mikroverkko|demand response|kysyntävastaava|energy efficiency|energiatehokkuus|building|rakennus|transport|kuljetus|industry|teollisuus|agriculture|maatalous|waste|jäte|circular economy|kiertotalous|recycling|kierräitys|reuse|uudelleenkäyttö|reduce|vähentäminen|refuse|kieltäminen|repair|korjaus|remanufacture|uudelleenvalmistus|upcycle|upcycling|downcycle|downcycling|lifecycle|elinkaari|lca|lca|carbon footprint|hiilijalanjälki|water footprint|vedenjalanjälki|ecological footprint|ekologinen jalanjälki|biodiversity|biodiversiteetti|ecosystem|ekosysteemi|conservation|suojelu|restoration|palauttaminen|rewilding|villistyminen|nature-based solutions|luonto-pohjaiset ratkaisut|blue carbon|sininen hiili|green infrastructure|vihreä infrastruktuuri|urban|kaupunkilainen|rural|maaseudullinen|smart city|älykäs kaupunki|resilient city|kestävä kaupunki|sustainable city|kestävä kaupunki|inclusive city|sisällyttävä kaupunki|equitable city|oikeudenmukainen kaupunki|livable city|asuttava kaupunki|walkable city|käveltävä kaupunki|bikeable city|pyörillä liikuteltava kaupunki|transit-oriented|joukkoliikenne-suuntautunut|mixed-use|sekäkäyttö|density|tiheys|zoning|zonointi|land use|maan käyttö|housing|asuminen|affordable|edullinen|homelessness|kodittomuus|gentrification|gentrifikaatio|displacement|siirtoutuminen|segregation|segregaatio|integration|integraatio|social housing|sosiaalinen asuminen|public housing|julkinen asuminen|cooperative|osuuskunta|community land trust|yhteisömaan luottamus|tenant|vuokranantaja|landlord|vuokra-antaja|rent|vuokra|eviction|karkotus|foreclosure|takaisinotto|mortgage|kiintolaina|interest|kor|principal|pääoma|amortization|amortisaatio|equity|omaisuus|leverage|velkakierto|ltv|ltv|dti|dti|credit score|luottopisteet|fico|fico|vantage|vantage|underwriting|alustus|origination|aloitus|servicing|hoito|securitization|arvopaperointi|mbs|mbs|abs|abs|cdos|cdos|clo|clo|rmbs|rmbs|cmbs|cmbs|agency|virasto|gnma|gnma|fnma|fnma|fhlmc|fhlmc|freddie mac|freddie mac|fannie mae|fannie mae|ginne mae|ginne mae|farmer mac|farmer mac|sallie mae|sallie mae|student loan|opiskelijalaina|auto loan|autolaina|credit card|luottokortti|personal loan|henkilölaina|payday loan|päiväraha|title loan|otsikkolaina|pawnshop|lombardi|rent-to-own|vuokra-omistukseen|buy now pay later|osta nyt maksa myöhemmin|bnpl|bnpl|installment|erä|revolving|pyörivä|line of credit|luottoraja|overdraft|yliluotto|charge card|laskukortti|debit card|debittikortti|prepaid card|ennakkomaksu kortti|gift card|lahjakortti|loyalty|uskollisuus|rewards|palkinnot|cashback|katepalautus|points|pisteet|miles|mailit|travel|matka|hotel|hotelli|flight|lento|car rental|autorental|insurance|vakuutus|visa|viisumi|passport|passi|tsa|tsa|global entry|global entry|nexus|nexus|sentri|sentri|clear|clear|lounge|huone|priority|etu|upgrade|päivitys|standby|varalla|overbooked|ylimääräinen|bumped|siirretty|delayed|viivästynyt|cancelled|peruutettu|refund|hyvitys|rebooking|uudelleenvaraus|compensation|kompensaatio|baggage|matkatavarat|lost|kadonnut|damaged|vahingoittunut|delayed|viivästynyt|claim|vaatimus|reimbursement|korvaus|travel insurance|matkavakuutus|medical|medikaalinen|evacuation|evakuointi|repatriation|palauttaminen|assistance|apu|concierge|concierge|travel agent|matkatoimisto|tour operator|matkatoimisto|package|paketti|cruise|risteily|all-inclusive|kaikki mukana|resort|resortspa|all-inclusive|kaikki mukana|adventure|seikkailu|expedition|retki|trekking|trekking|hiking|kävelyretki|mountaineering|vuoristelu|climbing|kiipeily|skiing|hiihto|snowboarding|lumilautailu|surfing|surfaus|diving|sukellus|snorkeling|pintasukellus|sailing|purjehtiminen|kayaking|melontaa|rafting|koskiraitoitus|fishing|kalastus|hunting|metsästys|wildlife|villieläimet|safari|safari|national park|kansallispuisto|reserve|suojelualue|sanctuary|suojelualue|conservation|suojelu|endangered|uhanalainen|extinct|sukupuutto|poaching|salametsästys|anti-poaching|salametsästyksen torjunta|ranger|suojelija|warden|vartija|guide|opas|porter|kantaja|cook|kokki|camp|leiri|base camp|perusleiri|summit|huippu|peak|huippu|ridge|selkä|glacier|jäätikkö|crevasse|reikä|avalanche|lumivyöry|icefall|jääputous|serac|serac|cornice|korkea reuna|bergschrund|bergschrund|randkluft|randkluft|moat|haarno|col|kol|pass|portti|summit push|huippuun nousu|acclimatization|sopeutuminen|altitude sickness|korkeustauti|hace|hace|hape|hape|diamox|diamox|oxygen|happi|pulse|sykke|heart rate|sydämen syke|saturation|kyllästys|spo2|spo2|acclimatized|sopeutunut|death zone|kuoleman vyöhyke|everest|everest|k2|k2|kangchenjunga|kangchenjunga|lhotse|lhotse|makalu|makalu|cho oyu|cho oyu|dhaulagiri|dhaulagiri|manaslu|manaslu|nanga parbat|nanga parbat|annapurna|annapurna|gasherbrum|gasherbrum|broad peak|broad peak|shishapangma|shishapangma|8000er|8000er|seven summits|seitse huippua|messner|messner|hillary|hillary|tenzing|tenzing|sherpa|sherpa|porter|kantaja|base camp|perusleiri|camp 1|camp 1|camp 2|camp 2|camp 3|camp 3|camp 4|camp 4|death zone|kuoleman vyöhyke|summit|huippu|descent|laskeutuminen|evacuation|evakuointi|rescue|pelastus|helicopter|helikopteri|fixed wing|kiintokanne|medevac|medevac|frostbite|haavauma|hypothermia|alilämpö|altitude sickness|korkeustauti|edema|ute|cerebral|aivojen|pulmonary|keuhkojen|haemorrhage|verenvuoto|thrombosis|tromboosi|embolism|embolia|stroke|aivohalvaus|heart attack|sydäninfarkti|cardiac arrest|sydämen pysähtyminen|cpr|cpr|defibrillator|defibrillaattori|aed|aed|first aid|ensiapu|wilderness|erämaa|remote| kaukana|emergency|hätä|sos|sos|mayday|mayday|pan-pan|pan-pan|securité|securité|distress|hädänmerkki|beacon|merkki|epirb|epirb|plb|plb|satellite|satelliitti|gps|gps|compass|kompassi|map|kartta|altimeter|korkeusmittari|watch|kello|radio|radio|phone|puhelin|satellite phone|satelliittipuhelin|sos|sos|emergency|hätä|help|apu|rescue|pelastus|evacuation|evakuointi|medical|medikaalinen|triage|triassio|treatment|hoito|evacuation|evakuointi|repatriation|palauttaminen|insurance|vakuutus|claim|vaatimus|reimbursement|korvaus|policy|politiikka|coverage|kattavuus|deductible|omavastuu|premium|premium|exclusion|poissulkeminen|limit|raja|exclusion|poissulkeminen|pre-existing|olemassa oleva|condition|tila|chronic|krooninen|acute|akutiini|mental|mielenterveys|physical|fyysinen|disability|vamma|pregnancy|raskaus|maternity|äitiys|paternity|isyys|parental|vanhempain|child|lasten|dependent|riippuvainen|benefit|etu|allowance|tuki|pension|eläke|social security|sosiaaliturva|unemployment|työttömyys|disability|vamma|sick|sairas|injury|vamma|workers|työläiset|compensation|kompensaatio|employment|työllisyys|termination|päättyminen|resignation|eronnut|layoff|palkkaus|redundancy|ylimääräinen|severance|eroskompensaatio|notice|ilmoitus|period|jakso|gardening|puutarhanhoito|landscaping|maisema|lawn|nurmi|mowing|leikkaus|watering|kastelu|fertilizing|lannoitus|weeding|ruohonpoisto|pruning|leikkaus|planting|istutus|seasonal|kausittainen|spring|kevät|summer|kesä|autumn|syksy|winter|talvi|annual|vuosittainen|perennial|monivuotinen|annual|vuosittainen|biennial|kaksivuotinen|bulb|siipiruusu|tuber|siivu|rhizome|juurikasa|corm|kormus|seed|siite|seedling|taimi|sapling|tikka|cutting|leikkaus|grafting|entu|layering|kerroksittaminen|division|jako|propagation|kasvatus|hydroponics|hydroponiikka|aeroponics|aeroponiikka|aquaponics|akvaponiikka|vertical farming|pystviljely|indoor|sisätila|greenhouse|kasvihuone|cold frame|kylmä kehyks|hotbed|kuuma penkere|cloche|cloche|row cover|rivi peite|mulch|muutti|compost|komposti|manure|lanne|fertilizer|lannoite|pesticide|torjunta-aine|herbicide|herbisidi|insecticide|insektisidi|fungicide|fungisidi|rodenticide|rotantisidi|organic|luonnonmukainen|ipm|ipm|integrated|integroitu|pest|hääriö|disease|tauti|pathogen|patogeeni|virus|virus|bacteria|bakteeri|fungus|sieni|nematode|nemaattori|mite|hämähäkki|aphid|luis|whitefly|valkokuoriainen|spider mite|hämähäkkikuoriainen|thrips|trips|leafhopper|lehtihyppijä|mealybug|rahkakuoriainen|scale|suojakuoriainen|caterpillar|toukka|borer|kaivaja|miner|kaivaja|beetle|kääpiö|weevil|kääpiö|moth|yöperhonen|butterfly|perhonen|wasp|ampiainen|hornet|suurampiainen|bee|mehiläinen|ant|muurahainen|termite|termite|cockroach|kääpiö|flea|kirppu|tick|punkki|mite|hämähäkki|lice|tuhat|bedbug|vuoteenkirppu|mosquito|hyttynen|fly|kärpänen|gnat|sääski|midges|sääsket|wasp|ampiainen|hornet|suurampiainen|bee|mehiläinen|bumblebee|humle|honeybee|mesi|solitary|erillinen|social|sosiaalinen|colony|kolonia|hive|pesä|queen|kuningatar|drone|trutka|worker|työläinen|forager|kerääjä|nurse|hoitaja|guard|vartija|undertaker|haudankantaja|cleaner|siivooja|builder|rakentaja|architect|arkkitehti|engineer|insinööri|queen|kuningatar|drone|trutka|worker|työläinen|forager|kerääjä|nurse|hoitaja|guard|vartija|undertaker|haudankantaja|cleaner|siivooja|builder|rakentaja|architect|arkkitehti|engineer|insinööri/i
  for (const e of scraped) {
    if (nonMusicRe.test(e.title)) {
      continue // skip non-music events
    }
    const key = `${e.title.toLowerCase()}|${e.date.slice(0, 10)}|${e.location.toLowerCase()}`
    if (seen.has(key)) continue
    seen.add(key)
    deduped.push(e)
  }

  // Load existing curated keikka.json and merge (existing takes priority).
  let existing = []
  try {
    const fs = await import('node:fs/promises')
    const raw = await fs.readFile(new URL('../keikka/keikka.json', import.meta.url), 'utf8')
    const old = JSON.parse(raw)
    existing = Array.isArray(old.events) ? old.events : []
  } catch (e) {
    console.warn(`Could not load existing keikka.json: ${e.message}`)
  }

  const merged = [...existing]
  const mergedSeen = new Set()
  for (const e of existing) {
    const key = `${e.title.toLowerCase()}|${e.date.slice(0, 10)}|${e.location.toLowerCase()}`
    mergedSeen.add(key)
  }
  for (const e of deduped) {
    const key = `${e.title.toLowerCase()}|${e.date.slice(0, 10)}|${e.location.toLowerCase()}`
    if (mergedSeen.has(key)) continue
    mergedSeen.add(key)
    merged.push(e)
  }

  // Filter upcoming only, target genres, drop excluded genres.
  const upcoming = merged.filter((e) => {
    const d = parseIso(e.date)
    return isFuture(d) && TARGET_GENRES.has(e.mainGenre) && !EXCLUDED_GENRES.has(e.mainGenre)
  })

  upcoming.sort((a, b) => (a.date || '').localeCompare(b.date || ''))

  const payload = {
    generatedAt: new Date().toISOString(),
    nextUpdateAt: nextUpdateIso(),
    updateSchedule: ['06:00', '19:00'],
    timezone: 'Europe/Helsinki',
    total: upcoming.length,
    sources: [
      'https://api.hel.fi/linkedevents/v1/event/',
      'https://www.meteli.net/tapahtumat/',
      'https://ra.co/events/finland/helsinki',
    ],
    events: upcoming,
  }

  const outPath = new URL('../keikka/keikka.json', import.meta.url)
  await writeFile(outPath, JSON.stringify(payload, null, 2) + '\n', 'utf8')
  console.log(`Keikka events saved: ${upcoming.length} (scraped=${scraped.length}, existing=${existing.length}, merged=${merged.length})`)
}

run().catch((err) => {
  console.error(err)
  process.exit(1)
})
