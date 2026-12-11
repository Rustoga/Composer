import axios from 'axios';

const UA = 'KeikkaBot/1.0 (+https://rudolfwesterholm.com; rudolf@westerholm.com)';
const http = axios.create({ headers: { 'User-Agent': UA }, timeout: 30000 });
const html = (await http.get('https://www.rocks.fi/tapahtumat/')).data;

function eventBlocks(html) {
  const blockRe = /<article[\s\S]*?<\/article>|<div[^>]+(?:class=["'][^"']*(?:event|tapahtuma|gig|keikka)[^"']*)["'][\s\S]*?<\/div>|<li[\s\S]*?<\/li>/gi;
  const blocks = [...html.matchAll(blockRe)].map((m) => m[0]);
  return blocks;
}

const blocks = eventBlocks(html);
console.log('Total blocks:', blocks.length);
let count = 0;
for (const block of blocks) {
  if (block.includes('tapahtuma-inner') || block.includes('h2 mt-0') || block.includes('entry-content')) {
    count++;
    if (count <= 3) console.log('Block', count, ':', block.slice(0, 300));
  }
}
console.log('Matching blocks:', count);