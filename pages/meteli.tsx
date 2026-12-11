import Head from 'next/head'

export default function MeteliPage() {
  return (
    <>
      <Head>
        <title>Keikat – Meteli.net | Rudolf Westerholm</title>
        <meta name="description" content="Tulevat keikat ja konsertit Meteli.net:stä – metalli, rock, pop ja muu." />
      </Head>
      <main style={{
        minHeight: '100vh',
        background: '#000',
        color: '#f2f2f2',
        fontFamily: 'ui-sans-serif, system-ui, -apple-system, sans-serif',
        padding: '20px',
        maxWidth: '800px',
        margin: '0 auto'
      }}>
        <header style={{ marginBottom: '24px' }}>
          <h1 style={{
            margin: '0 0 8px',
            fontSize: 'clamp(1.5rem, 4vw, 2.5rem)',
            fontWeight: 700,
            color: '#fff'
          }}>
            🎸 Meteli.net Keikat
          </h1>
          <p style={{ margin: 0, color: '#9a9a9a', lineHeight: 1.6 }}>
            Tulevat keikat ja konsertit <a href="https://www.meteli.net" target="_blank" rel="noreferrer" style={{ color: '#fbbf24' }}>Meteli.net</a>:stä – metalli, rock, techno ja muu.
          </p>
        </header>

        <div style={{
          background: '#0a0a0a',
          border: '1px solid #262626',
          borderRadius: '16px',
          padding: '24px',
          marginBottom: '24px'
        }}>
          <h2 style={{
            margin: '0 0 16px',
            fontSize: '14px',
            fontWeight: 700,
            letterSpacing: '0.1em',
            textTransform: 'uppercase',
            color: '#fff'
          }}>
            ℹ️ Tietoja tästä sivusta
          </h2>
          <p style={{ margin: '0 0 12px', color: '#9a9a9a', lineHeight: 1.6 }}>
            Tämä sivu näyttää keikkoja Meteli.net:n WordPress REST API:sta haettuna.
            Data päivitettään automaattisesti samalla aikataululla kuin muut keikka-sivustot (06:00 &amp; 19:00).
          </p>
          <p style={{ margin: 0, color: '#9a9a9a', lineHeight: 1.6, fontSize: '13px' }}>
            <strong>API:</strong> <code style={{ background: '#1a1a1a', padding: '2px 6px', borderRadius: '4px' }}>
            https://www.meteli.net/wp-json/wp/v2/tapahtuma
            </code>
          </p>
        </div>

        <div style={{
          background: '#0a0a0a',
          border: '1px solid #262626',
          borderRadius: '16px',
          padding: '24px',
          marginBottom: '24px'
        }}>
          <h2 style={{
            margin: '0 0 16px',
            fontSize: '14px',
            fontWeight: 700,
            letterSpacing: '0.1em',
            textTransform: 'uppercase',
            color: '#fff'
          }}>
            🔗 Linkit
          </h2>
          <div style={{ display: 'flex', flexWrap: 'wrap', gap: '8px' }}>
            <a href="https://www.meteli.net/tapahtumat/" target="_blank" rel="noreferrer" style={{
              padding: '10px 16px',
              border: '1px solid #262626',
              borderRadius: '8px',
              textDecoration: 'none',
              color: '#f2f2f2',
              background: '#1a1a1a',
              fontSize: '14px',
              transition: 'all 0.15s'
            }}>
              📅 Meteli.net Tapahtumat
            </a>
            <a href="/keikka/" style={{
              padding: '10px 16px',
              border: '1px solid #262626',
              borderRadius: '8px',
              textDecoration: 'none',
              color: '#f2f2f2',
              background: '#1a1a1a',
              fontSize: '14px',
              transition: 'all 0.15s'
            }}>
              🎸 Kaikki Keikat (Yhdistetty)
            </a>
            <a href="/admin/" style={{
              padding: '10px 16px',
              border: '1px solid #262626',
              borderRadius: '8px',
              textDecoration: 'none',
              color: '#f2f2f2',
              background: '#1a1a1a',
              fontSize: '14px',
              transition: 'all 0.15s'
            }}>
              ⚙️ Admin Panel
            </a>
            <a href="/kysy/" style={{
              padding: '10px 16px',
              border: '1px solid #262626',
              borderRadius: '8px',
              textDecoration: 'none',
              color: '#f2f2f2',
              background: '#1a1a1a',
              fontSize: '14px',
              transition: 'all 0.15s'
            }}>
              ❓ Kysy AI:lta
            </a>
          </div>
        </div>

        <div style={{
          background: '#0a0a0a',
          border: '1px solid #262626',
          borderRadius: '16px',
          padding: '24px'
        }}>
          <h2 style={{
            margin: '0 0 16px',
            fontSize: '14px',
            fontWeight: 700,
            letterSpacing: '0.1em',
            textTransform: 'uppercase',
            color: '#fff'
          }}>
            📊 Keikkatilastot
          </h2>
          <p style={{ margin: 0, color: '#9a9a9a', lineHeight: 1.6 }}>
            Keikkalista ja tilastot näkyvät pääkeikkasivulla, joka yhdistää Meteli.netin datan muihin lähteisiin
            (Linked Events, Resident Advisor, paikalliset keikkapaikat).
          </p>
        </div>
      </main>
    </>
  )
}