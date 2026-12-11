import type { NextPage } from 'next'
import { useState, FormEvent } from 'react'
import Head from 'next/head'
import styles from './Kysy.module.css'

const Kysy: NextPage = () => {
  const [title, setTitle] = useState('')
  const [description, setDescription] = useState('')
  const [priority, setPriority] = useState<'low' | 'medium' | 'high'>('medium')
  const [submitting, setSubmitting] = useState(false)

  const handleSubmit = (e: FormEvent) => {
    e.preventDefault()
    if (!title.trim()) return

    setSubmitting(true)

    const labels = ['task', `priority:${priority}`]
    const body = [
      `## Task submitted from mobile`,
      `**Priority:** ${priority.toUpperCase()}`,
      `**Submitted:** ${new Date().toLocaleString('fi-FI')}`,
      '',
      '---',
      '',
      description.trim() || '*No description provided*',
    ].join('\n')

    const params = new URLSearchParams({
      title: `[TASK] ${title.trim()}`,
      body,
      labels: labels.join(','),
    })

    const issueUrl = `https://github.com/Rustoga/Composer/issues/new?${params.toString()}`
    window.open(issueUrl, '_blank')

    setTitle('')
    setDescription('')
    setSubmitting(false)
  }

  return (
    <>
      <Head>
        <title>Kysy – Ask AI</title>
        <meta name="viewport" content="width=device-width, initial-scale=1.0" />
        <meta name="theme-color" content="#000000" />
      </Head>
      <div className={styles.container}>
        <header className={styles.header}>
          <h1 className={styles.title}>❓ Kysy</h1>
          <p className={styles.subtitle}>Ask the AI – creates a GitHub issue</p>
        </header>

        <form onSubmit={handleSubmit} className={styles.form}>
          <div className={styles.field}>
            <label htmlFor="title" className={styles.label}>Title *</label>
            <input
              id="title"
              type="text"
              value={title}
              onChange={(e) => setTitle(e.target.value)}
              placeholder="e.g. Fix meteli.net image scraping"
              className={styles.input}
              required
              autoFocus
            />
          </div>

          <div className={styles.field}>
            <label htmlFor="description" className={styles.label}>Description</label>
            <textarea
              id="description"
              value={description}
              onChange={(e) => setDescription(e.target.value)}
              placeholder="Details, context, links, error messages..."
              className={styles.textarea}
              rows={5}
            />
          </div>

          <div className={styles.field}>
            <label className={styles.label}>Priority</label>
            <div className={styles.priorityGroup} role="radiogroup">
              {['low', 'medium', 'high'].map((p) => (
                <label key={p} className={`${styles.priorityLabel} ${priority === p ? styles.active : ''}`}>
                  <input
                    type="radio"
                    name="priority"
                    value={p}
                    checked={priority === p}
                    onChange={() => setPriority(p as 'low' | 'medium' | 'high')}
                    className={styles.priorityInput}
                  />
                  <span className={`${styles.priorityText} ${styles[p]}`}>
                    {p === 'low' ? '🟢 Low' : p === 'medium' ? '🟡 Medium' : '🔴 High'}
                  </span>
                </label>
              ))}
            </div>
          </div>

          <button
            type="submit"
            disabled={!title.trim() || submitting}
            className={`${styles.submitBtn} ${!title.trim() ? styles.disabled : ''}`}
          >
            {submitting ? 'Opening GitHub...' : '📤 Create Task on GitHub'}
          </button>
        </form>

        <div className={styles.howItWorks}>
          <h3>How it works</h3>
          <ol>
            <li>Fill in title &amp; description</li>
            <li>Tap <strong>"Create Task on GitHub"</strong></li>
            <li>GitHub issue page opens – tap <strong>"Submit new issue"</strong></li>
            <li>AI picks it up from GitHub Issues</li>
          </ol>
        </div>

        <nav className={styles.nav}>
          <a href="/keikka/" className={styles.navLink}>← Keikka</a>
          <a href="/admin" className={styles.navLink}>Admin →</a>
        </nav>
      </div>
    </>
  )
}

export default Kysy