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

// Test the Post Bar parser logic - find all event blocks
const eventBlocks = html.match(/<article[^>]*class=["'][^"']*event[^"']*["'][^>]*>[\s\S]*?<\/article>/gi);
console.log('Event blocks found:', eventBlocks?.length || 0);

if (eventBlocks && eventBlocks.length > 0) {
  const block = eventBlocks[0];
  console.log('First block:', block.slice(0, 800));
  
  // Date from <time datetime="2026-12-18">
  const dateMatch = block.match(/<time[^>]+datetime=["']([^"']*)["']/i);
  let dateText = dateMatch ? dateMatch[1] : '';
  console.log('Date from time tag:', dateText);
  
  if (!dateText) {
    dateText = attr(block, 'datetime') || firstText(block, ['time']) || '';
    console.log('Fallback dateText:', dateText);
  }
  
  // Door time from <div class="admission-info">Doors: 22-05</div>
  const doorsMatch = block.match(/<div[^>]+class=["']admission-info[^"']*["'][^>]*>([\s\S]*?)<\/div>/i);
  let doorTime = '';
  if (doorsMatch) {
    const doorsText = stripHtml(doorsMatch[1]);
    console.log('Admission info text:', doorsText);
    const timeMatch = doorsText.match(/Doors?:\s*(\d{1,2})[-:](\d{2})/i);
    if (timeMatch) {
      doorTime = `${timeMatch[1]}:${timeMatch[2]}`;
      console.log('Door time:', doorTime);
      if (dateText && !dateText.includes('T')) {
        dateText = `${dateText}T${doorTime}:00`;
        console.log('Combined dateText:', dateText);
      }
    }
  }
  
  // Test parsing
  function parseIso(s) {
    if (!s) return null;
    const d = new Date(s);
    if (isNaN(d.getTime())) return null;
    const y = d.getUTCFullYear();
    if (y < 2000 || y > 2100) return null;
    return d;
  }
  
  const parsed = parseIso(dateText);
  console.log('Parsed date:', parsed);
  console.log('Parsed date ISO:', parsed?.toISOString());
  
  // Test toHelsinkiIso
  if (parsed) {
    const pt = new Intl.DateTimeFormat('en-CA', {
      timeZone: 'Europe/Helsinki',
      year: 'numeric', month: '2-digit', day: '2-digit',
      hour: '2-digit', minute: '2-digit', second: '2-digit',
      hour12: false,
    }).formatToParts(parsed);
    const o = Object.fromEntries(pt.map((p) => [p.type, p.value]));
    console.log('Helsinki time:', `${o.year}-${o.month}-${o.day}T${o.hour}:${o.minute}:${o.second}`);
  }
}

function attr(html, name) {
  const m = new RegExp(`${name}\\s*=\\s*["']([^"']*)["']`, 'i').exec(html);
  return m ? m[1] : '';
}

function firstText(html, tags) {
  for (const t of tags) {
    const m = new RegExp(`<${t}[^>]*>([\\s\\S]*?)<\\/${t}>`, 'i').exec(html);
    if (m) return stripHtml(m[1]);
  }
  return '';
}