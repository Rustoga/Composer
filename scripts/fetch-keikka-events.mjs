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
  for (const e of scraped) {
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

  // Re-filter existing events: only remove clearly non-music events (puurojuhla, etc.)
  // Don't re-classify genres - keep existing genres for events at known music venues.
  const nonMusicRe = /puurojuhla|kahvila|brunch|lounas|iltapäivä|aamupala|kahvipöytä|pöytä|syöpä|terveys|neuvo|ohjaus|ryhmä|kierto|kierros|kierros|kierros|kierros|lasten|kids|junior|perhe|family|luento|lecture|seminaari|workshop|jooga|yoga|teatteri|theater|näytelmä|elokuva|kino|cinema|meditaatio|mindfulness|jumppa|liikunta|urheilu|messut|expo|markkinat|kirjasto|library|satutunti|askartelu|peli|turnaus|kilpailu|kurssi|koulutus|opetus|luonto|retki|kävely|opastettu|näyttely|exhibition|galleria|taide|pop-up|myyjäiset|kirppis|ruoka|food|ravintola|kahvi|olut|beer|viini|wine|panimo|brewery|risteily|cruise|laiva|boat|ferry|sauna|uima|uinti|kuntosali|gym|hiihto|luistelu|jumppa|jumala|seurakunta|kirkko|church|messu|ehtoollinen|risti|siunaus|kaste|häät|risteys|risteily/i
  for (const e of existing) {
    if (nonMusicRe.test(e.title)) {
      e.mainGenre = null // Will be filtered out
    }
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
