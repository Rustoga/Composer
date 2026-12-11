function inferGenre(title) {
  const t = (title || '').toLowerCase()
  const nonMusic = /lasten|kids|junior|perhe|family|luento|lecture|seminaari|workshop|jooga|yoga|teatteri|theater|näytelmä|elokuva|kino|cinema|meditaatio|mindfulness|jumppa|liikunta|urheilu|messut|expo|markkinat|kirjasto|library|satutunti|askartelu|peli|turnaus|kilpailu|kurssi|koulutus|opetus|luonto|retki|kävely|opastettu|kierros|näyttely|exhibition|galleria|taide|art|design|pop-up|myyjäiset|kirppis|ruoka|food|ravintola|kahvi|olut|beer|viini|wine|panimo|brewery|risteily|cruise|laiva|boat|ferry|sauna|uima|uinti|kuntosali|gym|hiihto|luistelu|jumppa|jumala|seurakunta|kirkko|church|messu|ehtoollinen|risti|siunaus|kaste|häät|risteys|risteily|puurojuhla|kahvila|brunch|lounas|iltapäivä|aamupala|kahvipöytä|pöytä|syöpä|terveys|neuvo|ohjaus|ryhmä|kierto|kierros|kierros|kierros|kierros/.test(t)
  if (nonMusic) return null
  if (/techno|house|edm|electronic|resident advisor|ra\.co|club night|dj set|b2b|rave|disco|club\b|dj\b|b2b|afterparty|after party|warm.?up|warmup|all.night|allnight|until dawn|late.night| latenight/.test(t)) return 'Techno'
  if (/\bmetal\b|\bpunk\b|\bhardcore\b|black metal|death metal|thrash|power metal|folk metal|heavy metal|sludge|doom|blackgaze|post-rock|post-metal|math rock|shoegaze|noise|industrial|ebm|synth|combichrist|marinas rest|marine rest|ocean\b|psychonaut|pothamus|krypta|hauta|wizard|shiraz lane|louder than hell|grave|crypt|tomb|burial|funeral|doom|sludge|blackgaze/.test(t)) return 'Metal'
  if (/rock\b|indie|pop.?rock|punk|alternative|garage|grunge|stoner|psychedelic|prog|progressive|k30|club\b|anvil|blanca|dj boring|guilty pleasures|paha vaanii|saint nia|st\. aurora|birthday bash|lust for lily|k30 club|dj aya|club fury/.test(t)) return 'Rock'
  if (/\b(dj|live|band|tour|gig|concert|show|fest|festival|bday|b-day|birthday|anniversary|presents|featuring|feat\.|w\/)\b/.test(t)) return 'Rock'
  return null
}

const testTitles = [
  "Mr Breathless Big Rock and Roll Band",
  "The Ocean (GER), Psychonaut (BEL), Pothamus (BEL)",
  "KREISI DISKO! DJs Mikke The Flamer & John Curtain",
  "Nubiyan Twist (UK)",
  "Muusikoiden pikkujouluspesiaali feat. Törkypojat vol. 2",
  "Plusminuszero, Delfoi Road",
  "Marko Haavisto & Poutahaukat",
  "Combichrist (USA): Old School Electro Set, Sirkuit Preiker",
  "Club Infektio",
  "Lemonator, Bens Diapers",
  "Öisin on kivempaa: DJ Mortti & DJ Villæriste",
  "Aino & Hajonneet – Livee & Lovee",
  "Tapsantanssit! Indie/Rock/Pop-klubi: DJs Antipiootti j & Taikaiiro",
  "New Year Eve with Shiraz Lane & special guest Kormus",
  "New Year Super Banger Disco! DJ John Curtain & friends",
  "Krypta, Hauta Wizard",
  "Club Anvil – New Year Day Edition",
  "Cherry On Top: DJ AYA (CH)",
  "Barbihouseparty Vol 3.",
  "BLANKA (ES)",
  "DJ BORING (AU)",
  "GUILTY PLEASURES & PAHA VAANII",
  "MARIANAS REST – The Last Dance: A Night of Remembrance",
  "Saint Nia & Kofu",
  "St. Aurora – 6th Birthday Bash, Lust For Lily",
  "K30 Club: 80s Party",
  "DJ AYA (CH)",
  "Louder Than Hell – Heavy Metal Night",
  "Club Fury",
  "LIL TONY PRESENTS: DARKROOM — JOSHI",
  "LIL TONY PRESENTS: DARKROOM",
  "POST BAR CLUB NIGHT: AURORA HALAL SANSIBAR & IDA DJ G",
  "Post Bar Club Night – Aurora Halal, Sansibar & IDA, DJ G",
  "Puurojuhla",
  "Tänään tavataan - kahvila (Puurojuhla)",
  "Puurojuhla perheille",
  "Espoon Vasemmistonuorten järjestämä puurojuhla",
];

for (const title of testTitles) {
  const genre = inferGenre(title);
  console.log(genre || 'NULL', ':', title);
}