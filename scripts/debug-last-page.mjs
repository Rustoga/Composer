import axios from 'axios'

const UA = 'KeikkaBot/1.0 (+https://rudolfwesterholm.com; rudolf@westerholm.com)'
const http = axios.create({
  headers: { 'User-Agent': UA, 'Accept-Language': 'fi-FI,fi;q=0.9,en;q=0.8' },
  timeout: 30000,
})

async function checkLastPage() {
  console.log('Fetching last page of events...')
  const res = await http.get('https://www.meteli.net/wp-json/wp/v2/tapahtuma', {
    params: { per_page: 50, page: 20, orderby: 'date', order: 'asc' }
  })

  let futureCount = 0
  const today = new Date()
  today.setHours(0, 0, 0, 0)

  for (const ev of res.data) {
    const start = new Date(ev.date_gmt || ev.date)
    const isFuture = start >= today
    if (isFuture) futureCount++

    if (futureCount <= 5) {
      console.log(`${isFuture ? 'FUTURE' : 'PAST '} | ${ev.date_gmt} | ${ev.title?.rendered}`)
    }
  }

  console.log(`\nFuture events on page 20: ${futureCount}`)
  console.log(`Total on page 20: ${res.data.length}`)
  console.log(`First event date: ${res.data[0]?.date_gmt}`)
  console.log(`Last event date: ${res.data[res.data.length-1]?.date_gmt}`)
}

checkLastPage().catch(console.error)