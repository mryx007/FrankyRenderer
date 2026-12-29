export const wikiUrl = 'https://github.com/mryx007/FrankyRenderer/wiki/';
const sourceUrl = new URL('./wiki/', import.meta.url);
const anchorPattern = /<a id="([\p{L}\p{N}_-]+)"><\/a>/gu;
const sources = new Map();

// The page prefix of each language; English pages have none.
export const prefixes = { de: 'DE-', zh: 'ZH-', ru: 'RU-', en: '' };

export function languageOf(id) {
  return Object.keys(prefixes).find(language => id.startsWith(prefixes[language]));
}

export function pagesFromSidebar(markdown) {
  const pages = new Map();
  for (const line of markdown.split(/\r?\n/)) {
    if (!line.startsWith('- ')) continue;
    for (const [, title, href] of line.matchAll(/\[([^\]]+)\]\(([^)]+)\)/g)) {
      const id = href.startsWith(wikiUrl) ? href.slice(wikiUrl.length) : href.endsWith('.md') ? href.slice(0, -3) : '';
      if (!/^[\w-]+$/.test(id)) continue;
      pages.set(id, { id, title, language: languageOf(id) });
    }
  }
  return [...pages.values()];
}

function plain(text) {
  return text.replace(/!?\[([^\]]*)\]\([^)]+\)/g, '$1')
    .replace(/<[^>]+>/g, '')
    .replace(/(^|\s)[-+*]\s+/, '$1')
    .replace(/[*`]|__/g, '')
    .replace(/\s+/g, ' ').trim();
}

export function headingSlug(title, slugs) {
  const slug = title.toLowerCase().replace(/[^\p{L}\p{N}\s_-]/gu, '').replace(/\s/g, '-');
  const duplicate = slugs.get(slug) ?? 0;
  slugs.set(slug, duplicate + 1);
  return duplicate ? `${slug}-${duplicate}` : slug;
}

export function indexPage(page, markdown) {
  const records = [];
  const slugs = new Map();
  let section = { title: page.title, anchor: '', lines: [] };
  let current = section;
  let pendingAnchor = '';
  let row = section;

  function add(record) {
    records.push(record);
    return record;
  }

  add(section);
  for (const raw of markdown.split(/\r?\n/)) {
    const line = raw.trim();
    if (!line || line === '---' || line.startsWith('![')) continue;
    const anchors = [...line.matchAll(anchorPattern)].map(match => match[1]);
    const bare = line.replace(anchorPattern, '').trim();
    const heading = bare.match(/^#{1,6}\s+(.+)/);

    if (heading) {
      const title = plain(heading[1]);
      const slug = headingSlug(title, slugs);
      section = add({ title, anchor: anchors.at(-1) || pendingAnchor || slug, lines: [] });
      current = section;
      pendingAnchor = '';
    } else if (!bare && anchors.length) {
      pendingAnchor = anchors.at(-1);
    } else if (bare.startsWith('|')) {
      const [title, ...cells] = bare.slice(1, -1).split(/(?<!\\)\|/).map(plain);
      if (!cells.length || /^[: -]+$/.test(title)) continue;
      if (bare.startsWith('| ![')) {
        if (cells[0]) row.lines.push(cells[0]);
        continue;
      }
      if (anchors.length) {
        row = add({ title, anchor: anchors.at(-1), lines: [cells.join(' · ')] });
      } else {
        row = current;
        current.lines.push([title, ...cells].join(' · '));
      }
    } else if (bare.startsWith('<summary>') && !bare.includes('Sources and implementation references')) {
      current = add({ title: plain(bare), anchor: section.anchor, lines: [] });
    } else if (bare === '</details>') {
      current = section;
    } else if (!bare.startsWith('<') && !/^(- )?\[.*?\]\(#/.test(bare) && !bare.startsWith('[')) {
      const text = plain(bare);
      if (text && !['On this page', 'Auf dieser Seite', '本页内容', 'На этой странице'].includes(text)) current.lines.push(text);
    }
  }
  return records.filter(record => record.lines.length).map(record => ({ ...record, page }));
}

async function readSource(id) {
  const response = await fetch(new URL(`${id}.md`, sourceUrl), { cache: 'no-cache', signal: AbortSignal.timeout(12000) });
  if (!response.ok) throw new Error(`Wiki source ${id} returned ${response.status}`);
  return response.text();
}

export function readPage(id) {
  if (!/^[\w-]+$/.test(id)) throw new Error('Invalid wiki page identifier');
  if (!sources.has(id)) {
    sources.set(id, readSource(id).catch(error => {
      sources.delete(id);
      throw error;
    }));
  }
  return sources.get(id);
}

export async function loadPages() {
  const pages = pagesFromSidebar(await readPage('_Sidebar'));
  if (!pages.length) throw new Error('The wiki sidebar contains no pages');
  return pages;
}

export async function loadWiki(pages) {
  const list = pages ?? await loadPages();
  const results = await Promise.allSettled(list.map(async page => indexPage(page, await readPage(page.id))));
  const records = results.flatMap(result => result.status === 'fulfilled' ? result.value : []);
  if (!records.length) throw new Error('No wiki pages could be read');
  return { records, incomplete: results.some(result => result.status === 'rejected') };
}

function normalized(value) {
  return value.toLowerCase().normalize('NFKD').replace(/\p{M}/gu, '').replace(/ß/g, 'ss');
}

function excerpt(line, terms) {
  const length = 200;
  if (line.length <= length) return line;
  const position = Math.min(...terms.map(term => normalized(line).indexOf(term)).filter(index => index >= 0));
  const start = Number.isFinite(position) ? Math.max(0, position - 55) : 0;
  const end = start + length;
  return `${start ? '…' : ''}${line.slice(start, end).trim()}${end < line.length ? '…' : ''}`;
}

// Russian words change their endings. Search for the part that stays the same.
const russianEnding = /(?:[аяеиу]?(?:ть|ет|ют|ит|ят|ли|ла|ло|л)|[иья]?(?:ями|ами|ях|ах|ям|ам)|[оеыи](?:го|му|ми|и|е|х|м)|[аяую][яю]|и[яюе]|[ое]в|[аяоеыиуюь])$/u;

function russianStem(term) {
  const word = term.replace(/(?<=.{4})с[яь]$/u, '');
  const stem = word.replace(russianEnding, '');
  return stem.length < 3 ? word : stem;
}

// Short Russian stems only count at the start of a word: "тен" is not part of "оттенок".
function contains(text, term) {
  if (!/^\p{Script=Cyrillic}{3,4}$/u.test(term)) return text.includes(term);
  return new RegExp(`(?<!\\p{L})${term}`, 'u').test(text);
}

// Chinese has no spaces between words. A longer Chinese term also matches when
// at least half of its character pairs occur, so word order does not matter.
function splitTerm(term) {
  if (/^\p{Script=Cyrillic}{4,}$/u.test(term)) return [russianStem(term)];
  if (!/^\p{Script=Han}{3,}$/u.test(term)) return [term];
  return [...term].slice(1).map((character, i) => [...term][i] + character);
}

export function findResults(records, query, language) {
  const phrase = normalized(query.trim()).replace(/\s+/g, ' ');
  if (!phrase) return [];
  const groups = phrase.split(' ')
    .flatMap(term => term.match(/\p{Script=Han}+|[^\p{Script=Han}]+/gu))
    .map(splitTerm);
  const terms = groups.flat();
  const matches = [];
  for (const record of records) {
    if (record.page.language !== language) continue;
    const title = normalized(record.title);
    const page = normalized(record.page.title);
    const lines = record.lines.map(normalized);
    const found = term => contains(title, term) || contains(page, term) || lines.some(line => contains(line, term));
    if (!groups.every(group => group.filter(found).length * 2 >= group.length)) continue;

    let index = 0;
    let best = -1;
    for (const [i, line] of lines.entries()) {
      const score = terms.filter(term => contains(line, term)).length + (line.includes(phrase) ? 2 : 0);
      if (score > best) {
        best = score;
        index = i;
      }
    }
    const score = (title === phrase || title.startsWith(`${phrase}: `) ? 25 : title.includes(phrase) ? 14 : 0)
      + (page === phrase ? (record.anchor ? 2 : 12) : 0)
      + terms.filter(term => contains(title, term)).length * 3
      + best;
    matches.push({ ...record, excerpt: excerpt(record.lines[index], terms), score });
  }
  matches.sort((a, b) => b.score - a.score);
  const seen = new Set();
  return matches.filter(match => {
    const key = `${match.page.id}#${match.anchor}`;
    if (seen.has(key)) return false;
    seen.add(key);
    return true;
  });
}
