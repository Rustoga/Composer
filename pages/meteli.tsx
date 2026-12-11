import Head from 'next/head'
import MeteliGigs from '../components/MeteliGigs'
import styles from './MeteliGigs.module.css'

export default function MeteliPage() {
  return (
    <>
      <Head>
        <title>Keikat – Meteli.net | Rudolf Westerholm</title>
        <meta name="description" content="Tulevat keikat ja konsertit Meteli.net:stä – metalli, rock, pop ja muu." />
      </Head>
      <main className={styles.container}>
        <MeteliGigs />
      </main>
    </>
  )
}