import axios from 'axios'

const UA = 'KeikkaBot/1.0 (+https://rudolfwesterholm.com; rudolf@westerholm.com)'
const http = axios.create({
  headers: { 'User-Agent': UA, 'Accept-Language': 'fi-FI,fi;q=0.9,en;q=0.8' },
  timeout: 30000,
})

async function debugMeteli() {
  console.log('Fetching first page...')
  const res = await http.get('https://www.meteli.net/wp-json/wp/v2/tapahtuma', {
    params: { per_page: 10, page: 1, orderby: 'date', order: 'desc' }
  })

  console.log(`Got ${res.data.length} events`)
  for (const ev of res.data) {
    const start = new Date(ev.date_gmt || ev.date)
    const today = new Date()
    today.setHours(0, 0, 0, 0)
    const isFuture = start >= today

    console.log(`${isFuture ? 'FUTURE' : 'PAST '} | ${ev.date_gmt} | ${ev.title?.rendered}`)
  }
}

debugMeteli().catch(console.error)