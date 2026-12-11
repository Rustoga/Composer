import axios from 'axios'

const UA = 'KeikkaBot/1.0 (+https://rudolfwesterholm.com; rudolf@westerholm.com)'
const http = axios.create({
  headers: { 'User-Agent': UA, 'Accept-Language': 'fi-FI,fi;q=0.9,en;q=0.8' },
  timeout: 30000,
})

async function debugDates() {
  console.log('Fetching events to check dates...')
  const res = await http.get('https://www.meteli.net/wp-json/wp/v2/tapahtuma', {
    params: { per_page: 50, page: 1, orderby: 'date', order: 'asc' }
  })

  let futureCount = 0
  let pastCount = 0
  const today = new Date()
  today.setHours(0, 0, 0, 0)

  for (const ev of res.data) {
    const start = new Date(ev.date_gmt || ev.date)
    const isFuture = start >= today
    if (isFuture) futureCount++
    else pastCount++

    if (futureCount <= 5 || pastCount <= 5) {
      console.log(`${isFuture ? 'FUTURE' : 'PAST '} | ${ev.date_gmt} | ${ev.title?.rendered}`)
    }
  }

  console.log(`\nFuture: ${futureCount}, Past: ${pastCount}`)
  console.log(`Total fetched: ${res.data.length}`)
  console.log(`First event date: ${res.data[0]?.date_gmt}`)
  console.log(`Last event date: ${res.data[res.data.length-1]?.date_gmt}`)
}

debugDates().catch(console.error)