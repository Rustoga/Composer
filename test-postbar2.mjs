import axios from 'axios';

const UA = 'KeikkaBot/1.0 (+https://rudolfwesterholm.com; rudolf@westerholm.com)';
const http = axios.create({ headers: { 'User-Agent': UA }, timeout: 30000 });

const html = (await http.get('https://www.postbar.fi/')).data;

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

// Find all event blocks
const eventBlocks = html.match(/<article[^>]*class=["'][^"']*event[^"']*["'][^>]*>[\s\S]*?<\/article>/gi);
console.log('Event blocks found:', eventBlocks?.length || 0);

if (eventBlocks) {
  for (const block of eventBlocks) {
    // Title
    const titleMatch = block.match(/<h3[^>]+class=["']event-title header[^"']*["'][^>]*>([\s\S]*?)<\/h3>/i)
    let title = titleMatch ? stripHtml(titleMatch[1]) : ''
    if (!title || title.length < 3) {
      title = firstText(block, ['h1', 'h2', 'h3', 'h4']) || ''
    }
    
    // Date from <time datetime="2026-12-18">
    const dateMatch = block.match(/<time[^>]+datetime=["']([^"']*)["']/i)
    let dateText = dateMatch ? dateMatch[1] : ''
    if (!dateText) {
      dateText = firstText(block, ['time']) || ''
    }
    
    // Door time from <div class="admission-info">Doors: 22-05</div>
    const doorsMatch = block.match(/<div[^>]+class=["']admission-info[^"']*["'][^>]*>([\s\S]*?)<\/div>/i)
    let doorTime = ''
    if (doorsMatch) {
      const doorsText = stripHtml(doorsMatch[1])
      console.log('Admission info:', doorsText)
      const timeMatch = doorsText.match(/Doors?:\s*(\d{1,2})[-:](\d{2})/i)
      if (timeMatch) {
        doorTime = `${timeMatch[1]}:${timeMatch[2]}`
        if (dateText && !dateText.includes('T')) {
          dateText = `${dateText}T${doorTime}:00`
        }
      }
    }
    
    // Event URL
    const urlMatch = block.match(/<a[^>]+class=["']event-link[^"']*["'][^>]*href=["']([^"']*)["']/i)
    const url = urlMatch ? (urlMatch[1].startsWith('http') ? urlMatch[1] : new URL(urlMatch[1], 'https://www.postbar.fi/').href) : firstLink(block, 'https://www.postbar.fi/')
    
    console.log('---')
    console.log('Title:', title)
    console.log('Date:', dateText)
    console.log('URL:', url)
  }
}