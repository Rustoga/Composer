'use client'

import { useState, useEffect, useMemo } from 'react'
import styles from './MeteliGigs.module.css'

interface Gig {
  id: string
  title: string
  date: string
  venue: string
  city: string
  artists: string
  type: string
  eventUrl: string
  imageUrl: string | null
  price: string | null
  ticketUrl: string | null
  source: string
}

interface GigsData {
  generatedAt: string
  source: string
  total: number
  events: Gig[]
}

export default function MeteliGigs() {
  const [data, setData] = useState<GigsData | null>(null)
  const [loading, setLoading] = useState(true)
  const [error, setError] = useState<string | null>(null)
  const [searchTerm, setSearchTerm] = useState('')
  const [cityFilter, setCityFilter] = useState('ALL')

  useEffect(() => {
    let mounted = true
    async function loadGigs() {
      try {
        const res = await fetch('/meteli-gigs.json', { cache: 'no-store' })
        if (!res.ok) throw new Error('Failed to load: ' + res.status)
        const json = await res.json()
        if (mounted) setData(json)
      } catch (err) {
        if (mounted) setError('Keikkojen lataus epäonnistui: ' + (err instanceof Error ? err.message : String(err)))
      } finally {
        if (mounted) setLoading(false)
      }
    }
    loadGigs()
    return () => { mounted = false }
  }, [])

  const cities = useMemo(() => {
    if (!data) return []
    const set = new Set(data.events.map(e => e.city).filter(c => c !== 'Tuntematon'))
    return ['ALL', ...Array.from(set).sort()]
  }, [data])

  const filteredEvents = useMemo(() => {
    if (!data) return []
    const today = new Date()
    today.setHours(0, 0, 0, 0)
    return data.events.filter(e => {
      const eventDate = new Date(e.date)
      if (eventDate < today) return false
      if (cityFilter !== 'ALL' && e.city !== cityFilter) return false
      if (!searchTerm) return true
      const q = searchTerm.toLowerCase()
      return (
        e.title.toLowerCase().includes(q) ||
        e.venue.toLowerCase().includes(q) ||
        e.city.toLowerCase().includes(q) ||
        e.artists.toLowerCase().includes(q) ||
        e.type.toLowerCase().includes(q)
      )
    })
  }, [data, searchTerm, cityFilter])

  const formatShortDate = (iso: string) => {
    const d = new Date(iso)
    if (Number.isNaN(d.getTime())) return iso
    return d.toLocaleString('fi-FI', { weekday: 'short', day: '2-digit', month: '2-digit', hour: '2-digit', minute: '2-digit' })
  }

  if (loading) {
    return (
      <section className={styles.meteliGigs} aria-label="Meteli.net keikat">
        <div className={styles.loading}>Ladataan keikkoja…</div>
      </section>
    )
  }

  if (error) {
    return (
      <section className={styles.meteliGigs} aria-label="Meteli.net keikat">
        <div className={styles.error}>{error}</div>
      </section>
    )
  }

  return (
    <section className={styles.meteliGigs} aria-label="Meteli.net keikat">
      <header className={styles.header}>
        <h2 className={styles.title}>🎸 Keikat – Meteli.net</h2>
        <p className={styles.subtitle}>
          {data?.total || 0} tulevaa keikkaa · Päivitetty {data?.generatedAt ? new Date(data.generatedAt).toLocaleString('fi-FI') : '—'}
        </p>
      </header>

      <div className={styles.toolbar}>
        <div className={styles.search}>
          <label htmlFor="gigs-search" className={styles.visuallyHidden}>Hae keikkoja</label>
          <input
            id="gigs-search"
            type="search"
            placeholder="Hae artistia, paikkaa, kaupunkia…"
            value={searchTerm}
            onChange={e => setSearchTerm(e.target.value)}
            className={styles.searchInput}
          />
        </div>
        <div className={styles.filter}>
          <label htmlFor="gigs-city" className={styles.visuallyHidden}>Kaupunki</label>
          <select
            id="gigs-city"
            value={cityFilter}
            onChange={e => setCityFilter(e.target.value)}
            className={styles.filterSelect}
          >
            {cities.map(city => (
              <option key={city} value={city}>
                {city === 'ALL' ? 'Kaikki kaupungit' : city}
              </option>
            ))}
          </select>
        </div>
      </div>

      {filteredEvents.length === 0 ? (
        <div className={styles.empty}>Ei keikkoja nykyisillä suodattimilla.</div>
      ) : (
        <div className={styles.grid}>
          {filteredEvents.map(event => (
            <article key={event.id} className={styles.card}>
              {event.imageUrl && (
                <div className={styles.image}>
                  <img
                    src={event.imageUrl}
                    alt=""
                    loading="lazy"
                    decoding="async"
                  />
                </div>
              )}
              <div className={styles.content}>
                <div className={styles.meta}>
                  <time className={styles.date} dateTime={event.date}>
                    {formatShortDate(event.date)}
                  </time>
                  <span className={styles.type}>{event.type}</span>
                </div>
                <h3 className={styles.title}>{event.title}</h3>
                <div className={styles.venue}>
                  <span className={styles.venueName}>{event.venue}</span>
                  {event.city !== 'Tuntematon' && (
                    <span className={styles.city}>, {event.city}</span>
                  )}
                </div>
                <div className={styles.actions}>
                  <a
                    href={event.eventUrl}
                    target="_blank"
                    rel="noopener noreferrer"
                    className={`${styles.btn} ${styles.btnPrimary}`}
                  >
                    Tapahtuma
                  </a>
                  {event.ticketUrl && event.ticketUrl !== event.eventUrl && (
                    <a
                      href={event.ticketUrl}
                      target="_blank"
                      rel="noopener noreferrer"
                      className={`${styles.btn} ${styles.btnSecondary}`}
                    >
                      Liput
                    </a>
                  )}
                </div>
              </div>
            </article>
          ))}
        </div>
      )}

      <footer className={styles.attribution}>
        <p>Keikkatiedot: <a href="https://www.meteli.net" target="_blank" rel="noopener noreferrer">Meteli.net</a></p>
      </footer>
    </section>
  )
}