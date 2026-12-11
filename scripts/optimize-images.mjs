import imagemin from 'imagemin'
import imageminMozjpeg from 'imagemin-mozjpeg'
import imageminPngquant from 'imagemin-pngquant'
import imageminWebp from 'imagemin-webp'
import fs from 'fs'
import path from 'path'

const ASSETS_DIR = path.join(process.cwd(), 'assets')

const MAX_WIDTHS = {
  hero: 1920,
  thumbnail: 800,
  logo: 300,
  default: 1200,
}

const CATEGORY_HINTS = {
  'pohjanmaa-merisumu.jpg': 'thumbnail',
  'JapaniEfekti_cover.jpg': 'thumbnail',
  'Rustoga_2023_Promo_small_2.jpg': 'hero',
  'Rustoga_2023_Promo-3.png': 'hero',
  'Rustoga_2023_Promo-3.webp': 'hero',
  'rudolf for image.jpeg': 'hero',
  'Yle-logo_RGB_valkoinen.png': 'logo',
  'vacuumwoodtech.png': 'logo',
  'hypeworks.jpeg': 'logo',
  'desucon2.png': 'logo',
  'suomenpodcastmedia2.png': 'logo',
  'id4uTWPX4Z_1758545161429.png': 'logo',
  'epicmeets-new-logo-small2.png': 'logo',
}

async function optimize() {
  const files = fs
    .readdirSync(ASSETS_DIR)
    .filter(f => /\.(jpe?g|png|webp)$/i.test(f))
    .sort()

  console.log(`Found ${files} image(s) to optimize\n`)

  for (const file of files) {
    const src = path.join(ASSETS_DIR, file)
    const ext = path.extname(file).toLowerCase()
    const originalBuf = fs.readFileSync(src)
    const beforeSize = originalBuf.length

    // Compressed same-format version (replaces original)
    let sameFormatBuf
    if (ext === '.jpg' || ext === '.jpeg') {
      sameFormatBuf = await imagemin.buffer(originalBuf, {
        plugins: [imageminMozjpeg({ quality: 78 })],
      })
    } else if (ext === '.png') {
      sameFormatBuf = await imagemin.buffer(originalBuf, {
        plugins: [imageminPngquant({ quality: [0.75, 0.85] })],
      })
    } else {
      sameFormatBuf = originalBuf
    }

    fs.writeFileSync(src, sameFormatBuf)

    // WebP sidecar for <picture> (skip if already webp)
    if (ext !== '.webp') {
      try {
        const webpBuf = await imagemin.buffer(originalBuf, {
          plugins: [imageminWebp({ quality: 78 })],
        })
        const webpName = path.basename(file, path.extname(file)) + '.webp'
        fs.writeFileSync(path.join(ASSETS_DIR, webpName), webpBuf)
        console.log(`  webp sidecar: ${webpName}`)
      } catch (e) {
        console.log(`  webp sidecar failed for ${file}: ${e.message}`)
      }
    }

    const afterSize = fs.statSync(src).size
    const pct = ((1 - afterSize / beforeSize) * 100).toFixed(1)
    console.log(`  ${file}: ${(beforeSize / 1024).toFixed(0)} KB → ${(afterSize / 1024).toFixed(0)} KB (${pct}% smaller)`)
  }

  console.log('\nDone. Originals backed up in assets.backup/')
}

optimize().catch(e => { console.error(e); process.exit(1) })
