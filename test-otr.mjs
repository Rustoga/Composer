import axios from 'axios';

const UA = 'KeikkaBot/1.0 (+https://rudolfwesterholm.com; rudolf@westerholm.com)';
const http = axios.create({ headers: { 'User-Agent': UA }, timeout: 30000 });

const html = (await http.get('https://www.rocks.fi/tapahtumat/')).data;

function eventBlocks(html) {
  const blockRe = /<article[\s\S]*?<\/article>|<div[^>]+(?:class=["'][^"']*(?:event|tapahtuma|gig|keikka)[^"']*)["'][\s\S]*?<\/div>|<li[\s\S]*?<\/li>/gi;
  const blocks = [...html.matchAll(blockRe)].map((m) => m[0]);
  return blocks;
}

function stripHtml(s) {
  return String(s || '')
    .replace(/<[^>]*>/g, ' ')
    .replace(/&nbsp;/gi, ' ')
    .replace(/&amp;/gi, '&')
    .replace(/&lt;/gi, '<')
    .replace(/&gt;/gi, '>')
    .replace(/&quot;/gi, '"')
    .replace(/&#39;/gi, "'")
    .replace(/&apos;/gi, "'")
    .replace(/\s+/g, ' ')
    .trim();
}

function firstLink(html, baseUrl) {
  const m = /<a[^>]+href\s*=\s*["']([^"']*)["']/i.exec(html);
  if (!m) return '';
  const u = m[1];
  try {
    return u.startsWith('http') ? u : new URL(u, baseUrl).href;
  } catch (e) {
    return u;
  }
}

function firstText(html, tags) {
  for (const t of tags) {
    const m = new RegExp(`<${t}[^>]*>([\\s\\S]*?)<\\/${t}>`, 'i').exec(html);
    if (m) return stripHtml(m[1]);
  }
  return '';
}

function attr(html, name) {
  const m = new RegExp(`${name}\\s*=\\s*["']([^"']*)["']`, 'i').exec(html);
  return m ? m[1] : '';
}

function parseOnTheRocksBlock(block, baseUrl) {
  const title = firstText(block, ['h1', 'h2', 'h3', 'h4']) || ''
  if (!title || title.length < 3) return null

  const dateMatch = block.match(/<span[^>]+class=["']date-info["'][^>]*>([\s\S]*?)<\/span>/i);
  let dateText = dateMatch ? stripHtml(dateMatch[1]) : '';
  if (!dateText) {
    dateText = attr(block, 'datetime') || firstText(block, ['time']) || '';
  }

  let genre = null
  const genreMatch = block.match(/tapahtumaluokka-(\w+)/i)
  if (genreMatch) {
    const g = genreMatch[1].toLowerCase()
    if (g === 'metal' || g === 'punk' || g === 'hardcore' || g === 'industrial') genre = 'Metal'
    else if (g === 'rock' || g === 'pop' || g === 'iskelma' || g === 'folk' || g === 'other') genre = 'Rock'
    else if (g === 'dj' || g === 'techno' || g === 'electronic' || g === 'house' || g === 'edm') genre = 'Techno'
    else if (g === 'soul-rnb' || g === 'rap' || g === 'stand-up') genre = null
  }

  const url = firstLink(block, baseUrl)
  return { title, dateText, url, genre }
}

function parseIso(s) {
  if (!s) return null
  const d = new Date(s)
  if (isNaN(d.getTime())) return null
  const y = d.getUTCFullYear()
  if (y < 2000 || y > 2100) return null
  return d
}

function parseDateFi(s) {
  if (!s) return null
  const iso = parseIso(s)
  if (iso) return iso
  const m = s.match(/(\d{1,2})\.(\d{1,2})\.(\d{4})/)
  if (m) {
    const d = new Date(Date.UTC(Number(m[3]), Number(m[2]) - 1, Number(m[1])))
    if (!isNaN(d.getTime())) return d
  }
  const m2 = s.match(/(\d{1,2})\.(\d{1,2})\.(\d{4})\s+(\d{1,2}):(\d{2})/)
  if (m2) {
    const d = new Date(Date.UTC(Number(m2[3]), Number(m2[2]) - 1, Number(m2[1]), Number(m2[4]), Number(m2[5])))
    if (!isNaN(d.getTime())) return d
  }
  return null
}

function inferGenre(title) {
  const t = (title || '').toLowerCase()
  const nonMusic = /lasten|kids|junior|perhe|family|luento|lecture|seminaari|workshop|jooga|yoga|teatteri|theater|näytelmä|elokuva|kino|cinema|meditaatio|mindfulness|jumppa|liikunta|urheilu|messut|expo|markkinat|kirjasto|library|satutunti|askartelu|peli|turnaus|kilpailu|kurssi|koulutus|opetus|luonto|retki|kävely|opastettu|kierros|näyttely|exhibition|galleria|taide|art|design|pop-up|myyjäiset|kirppis|ruoka|food|ravintola|kahvi|olut|beer|viini|wine|panimo|brewery|risteily|cruise|laiva|boat|ferry|sauna|uima|uinti|kuntosali|gym|hiihto|luistelu|jumppa|jumala|seurakunta|kirkko|church|messu|ehtoollinen|risti|siunaus|kaste|häät|risteys|risteily/.test(t)
  if (nonMusic) return null
  if (/techno|house|edm|electronic|resident advisor|ra\.co|club night|dj set|b2b|rave/.test(t)) return 'Techno'
  if (/\bmetal\b|\bpunk\b|\bhardcore\b|black metal|death metal|thrash|power metal|folk metal|heavy metal|sludge|doom|blackgaze|post-rock|post-metal|math rock|shoegaze|noise|industrial|ebm|synth/.test(t)) return 'Metal'
  if (/rock\b/.test(t)) return 'Rock'
  return null
}

const blocks = eventBlocks(html);

for (let i = 0; i < blocks.length; i++) {
  const block = blocks[i];
  if (block.includes('tapahtuma-inner') || block.includes('h2 mt-0') || block.includes('entry-content')) {
    const parsed = parseOnTheRocksBlock(block, 'https://www.rocks.fi');
    if (!parsed) continue;
    const start = parseIso(parsed.dateText) || parseDateFi(parsed.dateText) || new Date(parsed.dateText);
    const genre = parsed.genre || inferGenre(parsed.title);
    console.log('Title:', parsed.title);
    console.log('  DateText:', parsed.dateText);
    console.log('  Parsed date:', start);
    console.log('  Genre:', genre);
    console.log('---');
  }
}