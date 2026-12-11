import axios from 'axios'

const UA = 'KeikkaBot/1.0 (+https://rudolfwesterholm.com; rudolf@westerholm.com)'
const http = axios.create({
  headers: { 'User-Agent': UA, 'Accept-Language': 'fi-FI,fi;q=0.9,en;q=0.8' },
  timeout: 30000,
})

async function testFull() {
  // Test taxonomy fetching
  const artistCache = new Map()
  const cityCache = new Map()
  const venueCache = new Map()
  const typeCache = new Map()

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

  await Promise.all([
    fetchAllTaxonomy('https://www.meteli.net/wp-json/wp/v2/artistit', artistCache),
    fetchAllTaxonomy('https://www.meteli.net/wp-json/wp/v2/kaupunki', cityCache),
    fetchAllTaxonomy('https://www.meteli.net/wp-json/wp/v2/paikka', venueCache),
    fetchAllTaxonomy('https://www.meteli.net/wp-json/wp/v2/tyyppi', typeCache),
  ])

  // Test genre inference
  function inferGenre(title, artists = []) {
    const t = (title || '').toLowerCase()
    const allText = [t, ...artists.map(a => a.toLowerCase())].join(' ')
    const nonMusic = /lasten|kids|junior|perhe|family|luento|lecture|seminaari|workshop|jooga|yoga|teatteri|theater|näytelmä|elokuva|kino|cinema|meditaatio|mindfulness|jumppa|liikunta|urheilu|messut|expo|markkinat|kirjasto|library|satutunti|askartelu|peli|turnaus|kilpailu|kurssi|koulutus|opetus|luonto|retki|kävely|opastettu|kierros|näyttely|exhibition|galleria|taide|art|design|pop-up|myyjäiset|kirppis|ruoka|food|ravintola|kahvi|olut|beer|viini|wine|panimo|brewery|risteily|cruise|laiva|boat|ferry|sauna|uima|uinti|kuntosali|gym|hiihto|luistelu|jumppa|jumala|seurakunta|kirkko|church|messu|ehtoollinen|risti|siunaus|kaste|häät|risteys|risteily/.test(allText)
    if (nonMusic) return null
    if (/techno|house|edm|electronic|resident advisor|ra\.co|club night|dj set|b2b|rave/.test(allText)) return 'Techno'
    if (/\bmetal\b|\bpunk\b|\bhardcore\b|black metal|death metal|thrash|power metal|folk metal|heavy metal|sludge|doom|blackgaze|post-rock|post-metal|math rock|shoegaze|noise|industrial|ebm|synth/.test(allText)) return 'Metal'
    if (/rock\b/.test(allText)) return 'Rock'
    return null
  }

  // Test events
  const res = await http.get('https://www.meteli.net/wp-json/wp/v2/tapahtuma', {
    params: { per_page: 10, page: 1, orderby: 'date', order: 'desc' }
  })

  for (const ev of res.data) {
    const start = new Date(ev.date_gmt || ev.date)
    const today = new Date()
    today.setHours(0, 0, 0, 0)
    const isFuture = start >= today

    const title = ev.title?.rendered || ''
    const artists = (ev.artistit || []).map(id => artistCache.get(id)).filter(Boolean)
    const genre = inferGenre(title, artists)

    console.log(`${isFuture ? 'FUTURE' : 'PAST '} | ${ev.date_gmt} | ${title}`)
    console.log(`  Artists: ${artists.join(', ')}`)
    console.log(`  Genre: ${genre}`)
  }
}

testFull().catch(console.error)