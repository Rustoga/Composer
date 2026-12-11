import type { NextPage } from 'next'
import { useState, useEffect } from 'react'
import Head from 'next/head'
import styles from './Admin.module.css'

interface KeikkaData {
  generatedAt: string
  nextUpdateAt: string
  total: number
  events: Array<{ date: string }>
}

const GITHUB_ACTIONS_URL = 'https://github.com/shind/Composer/actions/workflows/keikka-events.yml'
const GITHUB_RUNS_URL = 'https://github.com/shind/Composer/actions/workflows/keikka-events.yml/runs'

const Admin: NextPage = () => {
  const [keikkaData, setKeikkaData] = useState<KeikkaData | null>(null)

  useEffect(() => {
    loadKeikkaData()
  }, [])

  const loadKeikkaData = async () => {
    try {
      const res = await fetch('/keikka/keikka.json', { cache: 'no-store' })
      const data = await res.json()
      setKeikkaData(data)
    } catch (err) {
      console.error('Failed to load keikka data:', err)
    }
  }

  const formatDate = (iso: string) => {
    if (!iso) return '-'
    const d = new Date(iso)
    return d.toLocaleString('fi-FI', { dateStyle: 'medium', timeStyle: 'short' })
  }

  return (
    <>
      <Head>
        <title>Admin – Keikka Scraper</title>
        <meta name="viewport" content="width=device-width, initial-scale=1.0" />
      </Head>
      <div className={styles.container}>
        <div className={styles.card}>
          <h1 className={styles.title}>🎸 Keikka Scraper Admin</h1>
          
          <div className={styles.section}>
            <h2 className={styles.sectionTitle}>📊 Current Status</h2>
            <div className={styles.statusGrid}>
              <div className={styles.stat}>
                <span className={styles.statLabel}>Events</span>
                <span className={styles.statValue}>{keikkaData?.total ?? '—'}</span>
              </div>
              <div className={styles.stat}>
                <span className={styles.statLabel}>Last Updated</span>
                <span className={styles.statValue}>{keikkaData?.generatedAt ? formatDate(keikkaData.generatedAt) : '—'}</span>
              </div>
              <div className={styles.stat}>
                <span className={styles.statLabel}>Next Scheduled</span>
                <span className={styles.statValue}>{keikkaData?.nextUpdateAt ? formatDate(keikkaData.nextUpdateAt) : '—'}</span>
              </div>
              <div className={styles.stat}>
                <span className={styles.statLabel}>Upcoming</span>
                <span className={styles.statValue}>
                  {keikkaData?.events?.filter(e => new Date(e.date) >= new Date()).length ?? '—'}
                </span>
              </div>
            </div>
          </div>

          <div className={styles.section}>
            <h2 className={styles.sectionTitle}>🚀 Trigger Manual Scrape</h2>
            <div className={styles.buttonGroup}>
              <a 
                href={GITHUB_ACTIONS_URL} 
                target="_blank" 
                rel="noreferrer"
                className={styles.button}
              >
                ▶ Run on GitHub Actions
              </a>
              <a 
                href={GITHUB_RUNS_URL} 
                target="_blank" 
                rel="noreferrer"
                className={styles.buttonSecondary}
              >
                📋 View Recent Runs
              </a>
            </div>
            <p className={styles.hint}>
              Tap "Run on GitHub Actions" → "Run workflow" → "Run workflow" (green button)<br/>
              Works perfectly on mobile browser!
            </p>
          </div>

          <div className={styles.section}>
            <h2 className={styles.sectionTitle}>⚙️ Schedule</h2>
            <div className={styles.info}>
              <p>Auto-runs at <strong>06:00</strong> &amp; <strong>19:00</strong> Finnish time (EET/EEST)</p>
              <p>GitHub Actions: <code>.github/workflows/keikka-events.yml</code></p>
            </div>
          </div>

          <div className={styles.footer}>
            <a href="/keikka/" className={styles.backLink}>← Back to Keikka</a>
          </div>
        </div>
      </div>
    </>
  )
}

export default Admin