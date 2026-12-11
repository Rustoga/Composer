import axios from 'axios'

const UA = 'KeikkaBot/1.0 (+https://rudolfwesterholm.com; rudolf@westerholm.com)'
const http = axios.create({
  headers: { 'User-Agent': UA, 'Accept-Language': 'fi-FI,fi;q=0.9,en;q=0.8' },
  timeout: 30000,
})

async function debugEvents() {
  console.log('Fetching first page of events...')
  const res = await http.get('https://www.meteli.net/wp-json/wp/v2/tapahtuma', {
    params: { per_page: 20, page: 1, orderby: 'date', order: 'asc' }
  })

  for (const ev of res.data) {
    const start = new Date(ev.date_gmt || ev.date)
    const now = new Date()
    now.setHours(0, 0, 0, 0)
    const isFuture = start >= now

    const title = ev.title?.rendered || ''
    const genre = inferGenre(title)

    console.log(`Title: ${title}`)
    console.log(`  Date: ${ev.date_gmt} (future: ${isFuture})`)
    console.log(`  Genre: ${genre}`)
    console.log(`  Artist IDs: ${ev.artistit}`)
    console.log(`  Venue IDs: ${ev.paikka}`)
    console.log(`  City IDs: ${ev.kaupunki}`)
    console.log(`  Type IDs: ${ev.tyyppi}`)
    console.log(`  Link: ${ev.link}`)
    console.log(`  Yoast has image: ${ev.yoast_head_json?.schema?.['@graph']?.some(g => g.image?.url || (g['@type'] === 'ImageObject' && g.url))}`)
    console.log('---')
  }
}

function inferGenre(title) {
  const t = (title || '').toLowerCase()
  if (/techno|house|edm|electronic|resident advisor|ra\.co|club night|dj set|b2b|rave/.test(t)) return 'Techno'
  if (/\bmetal\b|\bpunk\b|\bhardcore\b|black metal|death metal|thrash|power metal|folk metal|heavy metal|sludge|doom|blackgaze|post-rock|post-metal|math rock|shoegaze|noise|industrial|ebm|synth/.test(t)) return 'Metal'
  if (/rock\b/.test(t)) return 'Rock'
  return null
}

debugEvents().catch(console.error)