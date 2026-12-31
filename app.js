import { findResults, languageOf, loadPages, loadWiki, prefixes, readPage } from './search.js?v=11';
import { renderMarkdown, resolveWikiLink } from './markdown.js?v=15';

const translations = {
  de: {
    name: 'Deutsch', tag: 'de', darkTheme: 'Dunkles Design', lightTheme: 'Helles Design',
    home: 'Startseite', chapters: 'Kapitel', sections: 'Auf dieser Seite', menu: 'Kapitel öffnen',
    skip: 'Zum Inhalt', language: 'Sprache', search: 'Wiki durchsuchen', submit: 'Suchen',
    searchResults: 'Suchergebnisse', returnToChapter: 'Zurück zum Kapitel',
    loading: 'Wiki wird geladen …', noMatches: 'Keine Treffer gefunden.',
    loadError: 'Das Wiki konnte nicht geladen werden.', pageError: 'Dieses Kapitel konnte nicht geladen werden.',
    missing: 'Dieses Kapitel gibt es nicht.', incomplete: 'Einige Wiki-Seiten konnten nicht geladen werden.',
    retry: 'Erneut laden', more: 'Mehr Treffer anzeigen', source: 'Quellseite auf GitHub', previous: 'Zurück', next: 'Weiter',
    intro: 'Die Anleitung für Bildqualität, HDR, Skalierung und Wiedergabe.',
    menuGuide: 'Menü bedienen', filterGuide: 'Filter auswählen',
    groupNames: ['Einstieg', 'Bild und Wiedergabe', 'Einrichtung und Hilfe'],
    count: (shown, total) => shown < total ? `${shown} von ${total} Treffern` : `${total} Treffer`,
  },
  en: {
    name: 'English', tag: 'en', darkTheme: 'Dark theme', lightTheme: 'Light theme',
    home: 'Home', chapters: 'Chapters', sections: 'On this page', menu: 'Open chapters',
    skip: 'Skip to content', language: 'Language', search: 'Search the wiki', submit: 'Search',
    searchResults: 'Search results', returnToChapter: 'Back to chapter',
    loading: 'Loading the wiki…', noMatches: 'No results found.',
    loadError: 'Could not load the wiki.', pageError: 'Could not load this chapter.',
    missing: 'This chapter does not exist.', incomplete: 'Some wiki pages could not be loaded.',
    retry: 'Try again', more: 'Show more results', source: 'Source page on GitHub', previous: 'Previous', next: 'Next',
    intro: 'The guide to picture quality, HDR, scaling and playback.',
    menuGuide: 'Using the menu', filterGuide: 'Choosing a filter',
    groupNames: ['Getting started', 'Picture and playback', 'Setup and help'],
    count: (shown, total) => shown < total ? `${shown} of ${total} results` : `${total} ${total === 1 ? 'result' : 'results'}`,
  },
  zh: {
    name: '中文', tag: 'zh-Hans', darkTheme: '深色主题', lightTheme: '浅色主题',
    home: '首页', chapters: '章节', sections: '本页内容', menu: '打开章节',
    skip: '跳到正文', language: '语言', search: '搜索 Wiki', submit: '搜索',
    searchResults: '搜索结果', returnToChapter: '返回章节',
    loading: '正在加载 Wiki…', noMatches: '没有找到结果。',
    loadError: '无法加载 Wiki。', pageError: '无法加载此章节。',
    missing: '此章节不存在。', incomplete: '部分 Wiki 页面无法加载。',
    retry: '重试', more: '显示更多结果', source: 'GitHub 上的源页面', previous: '上一页', next: '下一页',
    intro: '关于画质、HDR、缩放和播放的指南。',
    menuGuide: '使用菜单', filterGuide: '选择滤镜',
    groupNames: ['入门', '画面与播放', '设置与帮助'],
    count: (shown, total) => shown < total ? `${shown} / ${total} 条结果` : `${total} 条结果`,
  },
  ru: {
    name: 'Русский', tag: 'ru', darkTheme: 'Тёмная тема', lightTheme: 'Светлая тема',
    home: 'Главная', chapters: 'Разделы', sections: 'На этой странице', menu: 'Открыть разделы',
    skip: 'К содержимому', language: 'Язык', search: 'Поиск по вики', submit: 'Найти',
    searchResults: 'Результаты поиска', returnToChapter: 'Назад к разделу',
    loading: 'Вики загружается…', noMatches: 'Ничего не найдено.',
    loadError: 'Не удалось загрузить вики.', pageError: 'Не удалось загрузить этот раздел.',
    missing: 'Такого раздела нет.', incomplete: 'Некоторые страницы вики не загрузились.',
    retry: 'Повторить', more: 'Показать ещё', source: 'Исходная страница на GitHub', previous: 'Назад', next: 'Далее',
    intro: 'Руководство по качеству изображения, HDR, масштабированию и воспроизведению.',
    menuGuide: 'Работа с меню', filterGuide: 'Выбор фильтра',
    groupNames: ['Начало работы', 'Изображение и воспроизведение', 'Настройка и помощь'],
    count: (shown, total) => shown < total ? `Показано ${shown} из ${total}` : `Найдено: ${total}`,
  },
};
const groups = [
  ['Home', 'Using-the-menu', 'General'],
  ['Processing', 'Black-Bars-and-Zoom', 'Scaling', 'Color-Adjustment', 'Color-Management', 'HDR-and-Color-Mapping', 'Shaders'],
  ['Profiles', 'Shortcuts', 'Control-Channel', 'Troubleshooting', 'Sources'],
];
const byId = id => document.getElementById(id);
const appPath = new URL('./', location.href).pathname;
const article = byId('article');
const content = byId('content');
const layout = content.parentElement;
const breadcrumb = byId('breadcrumb');
const chapters = byId('chapters');
const sections = byId('sections');
const sectionPanel = byId('section-panel');
const menu = byId('menu');
const searchView = byId('search-view');
const query = byId('query');
const results = byId('results');
const status = byId('status');
const retry = byId('retry');
const more = byId('more');
const picture = byId('picture');
const themeButton = byId('theme');
const pageSize = 12;

let pages = new Map();
let active = readRoute();
let displayedId;
let routeVersion = 0;
let index;
let indexRequest;
let limit = pageSize;

function chapterId(id) {
  return id.replace(/^(?:DE|ZH|RU)-/, '');
}

// Links without a language open in English.
function readRoute() {
  const params = new URLSearchParams(location.search);
  const requested = params.get('page') || 'Home';
  const chosen = params.get('lang');
  const language = requested !== chapterId(requested) ? languageOf(requested)
    : Object.hasOwn(prefixes, chosen ?? '') ? chosen : 'en';
  const id = prefixes[language] + chapterId(requested);
  let anchor = '';
  try { anchor = decodeURIComponent(location.hash.substring(1)); } catch { /* leave a malformed fragment empty */ }
  return { language, id, anchor };
}

function routeHref(id, anchor = '') {
  const params = new URLSearchParams();
  params.set('lang', languageOf(id));
  if (chapterId(id) !== 'Home') params.set('page', chapterId(id));
  return `${appPath}?${params}${anchor ? `#${encodeURIComponent(anchor)}` : ''}`;
}

function element(tag, text, className) {
  const node = document.createElement(tag);
  if (text) node.textContent = text;
  if (className) node.className = className;
  return node;
}

function routeLink(label, id, anchor = '') {
  const link = element('a', label);
  link.href = routeHref(id, anchor);
  link.dataset.route = '';
  return link;
}

function setLanguage() {
  const locale = translations[active.language];
  document.documentElement.lang = locale.tag;
  byId('home-link').href = routeHref(prefixes[active.language] + 'Home');
  byId('skip').textContent = locale.skip;
  byId('language').setAttribute('aria-label', locale.language);
  menu.setAttribute('aria-label', locale.menu);
  chapters.setAttribute('aria-label', locale.chapters);
  sections.setAttribute('aria-label', locale.sections);
  byId('search-heading').textContent = locale.searchResults;
  byId('submit-search').textContent = locale.submit;
  byId('return-to-chapter').textContent = locale.returnToChapter;
  byId('query-label').textContent = locale.search;
  query.placeholder = locale.search;
  retry.textContent = locale.retry;
  more.textContent = locale.more;

  for (const language of Object.keys(prefixes)) {
    const link = byId(`lang-${language}`);
    const target = prefixes[language] + chapterId(active.id);
    link.href = routeHref(pages.has(target) ? target : prefixes[language] + 'Home', active.anchor);
    if (language === active.language) link.setAttribute('aria-current', 'true');
    else link.removeAttribute('aria-current');
  }
}

function showTheme() {
  const dark = siteTheme.dark();
  const locale = translations[active.language];
  themeButton.dataset.shown = dark ? 'dark' : 'light';
  themeButton.title = dark ? locale.lightTheme : locale.darkTheme;
  themeButton.setAttribute('aria-label', themeButton.title);
}

function buildNavigation() {
  const prefix = prefixes[active.language];
  const available = [...pages.values()].filter(page => page.language === active.language);
  const assigned = new Set(groups.flat());
  const categories = [groups[0], groups[1], [...groups[2], ...available.map(page => chapterId(page.id)).filter(id => !assigned.has(id))]];
  chapters.replaceChildren();

  categories.forEach((ids, group) => {
    const wrapper = element('section', '', 'nav-group');
    const title = element('h2', translations[active.language].groupNames[group]);
    const list = element('ul');
    for (const slug of ids) {
      const page = pages.get(prefix + slug);
      if (!page) continue;
      const item = element('li');
      const link = routeLink(page.title, page.id);
      if (page.id === active.id) link.setAttribute('aria-current', 'page');
      item.append(link);
      list.append(item);
    }
    if (list.childElementCount) {
      wrapper.append(title, list);
      chapters.append(wrapper);
    }
  });
}

function convertHome(doc, page) {
  const locale = translations[page.language];
  const prefix = prefixes[page.language];
  const hero = element('div', '', 'hero');
  const actions = element('div', '', 'hero-actions');
  actions.append(
    routeLink(locale.menuGuide, prefix + 'Using-the-menu'),
    routeLink(locale.filterGuide, prefix + 'Scaling', 'choosing-a-filter'),
  );
  hero.append(element('h1', 'FrankyRenderer Wiki'), element('p', locale.intro), actions);
  const initial = doc.firstElementChild;
  if (initial?.tagName === 'P' && /^(?:Welcome|Willkommen|欢迎|Добро пожаловать)/.test(initial.textContent)) initial.remove();

  const table = doc.querySelector('table');
  const cards = element('div', '', 'cards');
  for (const row of table?.querySelectorAll('tbody tr') ?? []) {
    const [name, description] = row.cells;
    const link = name?.querySelector('a[data-route]');
    if (!link || !description) continue;
    const tile = element('div', '', 'card');
    link.className = 'card-title';
    const copy = element('p');
    copy.append(...description.childNodes);
    tile.append(link, copy);
    cards.append(tile);
  }
  if (cards.childElementCount) table.replaceWith(cards);
  doc.prepend(hero);
}

// A table with pictures becomes a list: name, text and picture below each other.
// A fourth column is short and stands beside the name.
function pictureList(table) {
  const labels = [...table.tHead.rows[0].cells].map(cell => cell.textContent.trim());
  const list = element('div', '', 'entries');
  for (const row of table.tBodies[0].rows) {
    if (row.classList.contains('picture-row')) {
      const [picture, caption] = row.cells;
      list.lastElementChild.append(...picture.childNodes);
      if (caption) {
        const note = element('p', '', 'entry-caption');
        note.append(...caption.childNodes);
        list.lastElementChild.append(note);
      }
      continue;
    }
    const [name, text, use, load] = row.cells;
    const entry = element('section', '', 'entry');
    const head = element('div', '', 'entry-head');
    const title = element('h4');
    title.append(...name.childNodes);
    head.append(title);
    if (load?.textContent) head.append(element('span', `${labels[3]}: ${load.textContent}`, 'entry-note'));
    const copy = element('p');
    copy.append(...text.childNodes);
    entry.append(head, copy);
    if (use?.textContent) {
      const line = element('p', '', 'entry-use');
      line.append(element('span', `${labels[2]}: `), ...use.childNodes);
      entry.append(line);
    }
    list.append(entry);
  }
  return list;
}

// The pages before and after this one, in the order of the chapter list.
function buildPager(page) {
  const locale = translations[page.language];
  const order = groups.flat();
  const at = order.indexOf(chapterId(page.id));
  const pager = element('nav', '', 'pager');
  pager.setAttribute('aria-label', locale.chapters);
  if (at < 0) return pager;
  for (const [step, name] of [[-1, 'previous'], [1, 'next']]) {
    const target = pages.get(prefixes[page.language] + order[at + step]);
    if (!target) continue;
    const link = routeLink('', target.id);
    link.className = name;
    link.append(element('small', locale[name]), element('span', target.title));
    pager.append(link);
  }
  return pager;
}

function renderChapter(page, source) {
  const doc = document.createElement('template');
  doc.innerHTML = renderMarkdown(source);
  for (const link of doc.content.querySelectorAll('a[href]')) {
    const target = resolveWikiLink(link.getAttribute('href'), page.id, pages);
    if (!target) continue;
    link.href = routeHref(target.id, target.anchor);
    link.dataset.route = '';
  }

  const home = chapterId(page.id) === 'Home';
  if (home) convertHome(doc.content, page);
  else doc.content.prepend(element('h1', page.title));

  for (const table of doc.content.querySelectorAll('table')) {
    if (table.querySelector('.picture-row')) {
      table.replaceWith(pictureList(table));
      continue;
    }
    const wrapper = element('div', '', 'table-wrap');
    if (['Einstellung', 'Setting', '设置', 'Настройка'].includes(table.tHead?.rows[0]?.cells[0]?.textContent.trim())) {
      table.classList.add('settings-table');
    }
    table.replaceWith(wrapper);
    wrapper.append(table);
  }

  if (!home) boxPictures(doc.content);

  const sourceLink = element('a', translations[page.language].source);
  sourceLink.href = `https://github.com/mryx007/FrankyRenderer/blob/gh-pages/wiki/${page.id}.md`;
  const footer = element('p', '', 'article-source');
  footer.append(sourceLink);
  article.replaceChildren(doc.content, ...home ? [] : [buildPager(page)], footer);
  layout.classList.toggle('home', home);
  breadcrumb.hidden = home;
  breadcrumb.replaceChildren(routeLink(translations[page.language].home, prefixes[page.language] + 'Home'), document.createTextNode(' / ' + page.title));
  buildSectionList(home);
}

// A picture with its explanation becomes a box like the settings. Pictures that
// follow each other share one box. A list below, as for the menu, stays outside.
function boxPictures(content) {
  for (const picture of [...content.children]) {
    if (picture.tagName !== 'P' || picture.children.length !== 1 || picture.textContent.trim()) continue;
    const image = picture.querySelector('img');
    const caption = picture.nextElementSibling;
    if (!image || caption?.tagName !== 'P') continue;
    const entry = element('section', '', 'entry');
    const title = picture.previousElementSibling;
    if (title?.classList.contains('picture-title')) {
      const name = element('h4');
      name.append(...title.childNodes);
      entry.append(name);
      title.remove();
    }
    caption.className = 'entry-caption';
    let box = picture.previousElementSibling;
    if (!box?.classList.contains('pictures')) {
      box = element('div', '', 'entries pictures');
      picture.before(box);
    }
    picture.remove();
    entry.append(image, caption);
    box.append(entry);
  }
}

function buildSectionList(home) {
  const titles = [...article.querySelectorAll('h2[id^="doc-"]')];
  sectionPanel.hidden = home || !titles.length;
  sections.replaceChildren();
  if (sectionPanel.hidden) return;
  const label = translations[active.language].sections;
  const inlineTitle = [...article.children].find(node => node.tagName === 'P' && node.textContent.trim() === label);
  const inlineList = inlineTitle?.nextElementSibling;
  if (inlineList?.tagName === 'UL') {
    inlineTitle.classList.add('inline-toc');
    inlineList.classList.add('inline-toc');
    const list = inlineList.cloneNode(true);
    list.classList.remove('inline-toc');
    sections.append(element('h2', label), list);
    return;
  }
  const list = element('ul');
  for (const heading of titles) {
    const item = element('li');
    item.append(routeLink(heading.textContent, active.id, heading.id.slice(4)));
    list.append(item);
  }
  sections.append(element('h2', label), list);
}

// Marks the section being read. Towards the end of the page the reading line
// moves down, so the last short sections get their turn as well.
let jumped = {};
function markSection() {
  if (sectionPanel.hidden) return;
  const top = document.querySelector('.topbar').offsetHeight + 24;
  const range = Math.max(1, document.documentElement.scrollHeight - innerHeight);
  const left = Math.max(0, range - scrollY) / Math.min(range, innerHeight);
  const line = top + (innerHeight - top) * Math.max(0, 1 - left);
  let current;
  for (const link of sections.querySelectorAll('a')) {
    const anchor = decodeURIComponent(link.hash.slice(1));
    const target = byId(`doc-${anchor}`);
    if (!target) continue;
    if (jumped.anchor === anchor && Math.abs(jumped.y - scrollY) < 2) { current = link; break; }
    if (!current || target.getBoundingClientRect().top <= line) current = link;
  }
  const previous = sections.querySelector('[aria-current]');
  if (current === previous) return;
  previous?.removeAttribute('aria-current');
  if (!current) return;
  current.setAttribute('aria-current', 'location');
  const panel = sectionPanel.getBoundingClientRect();
  const box = current.getBoundingClientRect();
  if (box.top < panel.top + 40) sectionPanel.scrollTop += box.top - panel.top - 40;
  else if (box.bottom > panel.bottom - 40) sectionPanel.scrollTop += box.bottom - panel.bottom + 40;
}
let marking = 0;
function markSoon() {
  marking ||= requestAnimationFrame(() => { marking = 0; markSection(); });
}

function jump(anchor, focus) {
  jumped = {};
  if (anchor) {
    const target = byId(`doc-${anchor}`);
    if (target) {
      for (let detail = target.closest('details'); detail; detail = detail.parentElement?.closest('details')) detail.open = true;
      target.scrollIntoView({ block: 'start' });
      jumped = { anchor, y: scrollY };
      markSoon();
      if (focus) {
        target.tabIndex = -1;
        target.focus({ preventScroll: true });
      }
      return;
    }
  }
  window.scrollTo(0, 0);
  markSoon();
  if (focus) article.focus({ preventScroll: true });
}

function message(text, handler) {
  article.replaceChildren(element('p', text, 'loading'));
  if (handler) {
    const button = element('button', translations[active.language].retry, 'secondary-button');
    button.type = 'button';
    button.addEventListener('click', handler);
    article.append(button);
  }
  content.setAttribute('aria-busy', 'false');
}

async function showRoute(focus = false) {
  active = readRoute();
  setLanguage();
  showTheme();
  buildNavigation();
  const id = active.id;
  const version = ++routeVersion;
  const locale = translations[active.language];
  const page = pages.get(id);
  document.title = page && chapterId(id) !== 'Home' ? `${page.title} · FrankyRenderer Wiki` : 'FrankyRenderer Wiki';
  if (id === displayedId) {
    jump(active.anchor, focus);
    return;
  }
  displayedId = undefined;
  breadcrumb.hidden = true;
  sectionPanel.hidden = true;
  if (!page) {
    message(pages.size ? locale.missing : locale.loadError, pages.size ? undefined : init);
    return;
  }

  content.setAttribute('aria-busy', 'true');
  article.replaceChildren(element('p', locale.loading, 'loading'));
  try {
    const source = await readPage(id);
    if (version !== routeVersion) return;
    renderChapter(page, source);
    displayedId = id;
    content.setAttribute('aria-busy', 'false');
    jump(active.anchor, focus);
  } catch {
    if (version === routeVersion) message(locale.pageError, () => showRoute(focus));
  }
}

function showResults() {
  const term = history.state?.wikiSearch;
  if (!index || !term) return;
  const locale = translations[active.language];
  results.replaceChildren();
  const warning = index.incomplete ? locale.incomplete : '';
  const matches = findResults(index.records, term, active.language);
  const shown = matches.slice(0, limit);
  more.hidden = shown.length === matches.length;
  const summary = shown.length ? locale.count(shown.length, matches.length) : locale.noMatches;
  status.textContent = [summary, warning].filter(Boolean).join(' ');
  for (const record of shown) {
    const item = element('li');
    const language = translations[record.page.language];
    item.lang = language.tag;
    item.append(
      routeLink(record.title, record.page.id, record.anchor),
      element('p', `${record.page.title} · ${language.name}`, 'meta'),
      element('p', record.excerpt),
    );
    results.append(item);
  }
}

async function prepareSearch() {
  if (indexRequest) return indexRequest;
  retry.hidden = true;
  status.textContent = translations[active.language].loading;
  indexRequest = loadWiki(pages.size ? [...pages.values()] : undefined);
  try {
    index = await indexRequest;
    retry.hidden = !index.incomplete;
    showResults();
  } catch {
    status.textContent = translations[active.language].loadError;
    retry.hidden = false;
  } finally {
    indexRequest = undefined;
  }
}

function syncSearchView() {
  const term = history.state?.wikiSearch;
  searchView.hidden = !term;
  layout.classList.toggle('searching', Boolean(term));
  byId('skip').href = term ? '#search-view' : '#article';
  if (!term) return;
  query.value = term;
  limit = pageSize;
  if (!index) prepareSearch();
  else showResults();
}

function toggleMenu(open) {
  byId('sidebar').classList.toggle('open', open);
  menu.setAttribute('aria-expanded', String(open));
}

document.addEventListener('click', event => {
  const link = event.target.closest('a[data-route]');
  if (!link || event.defaultPrevented || event.button !== 0 || event.altKey || event.ctrlKey || event.shiftKey || event.metaKey) return;
  event.preventDefault();
  toggleMenu(false);
  if (link.href !== location.href || history.state?.wikiSearch) history.pushState(null, '', link.href);
  syncSearchView();
  showRoute(true);
});
// The files hold twice the size shown on the page.
function enlarge(image) {
  const large = picture.firstElementChild;
  large.src = image.src;
  large.alt = image.alt;
  picture.showModal();
  picture.scrollTo(0, 0);
}
article.addEventListener('click', event => {
  if (event.target.matches('img[role="button"]')) enlarge(event.target);
});
article.addEventListener('keydown', event => {
  if (!event.target.matches('img[role="button"]') || (event.key !== 'Enter' && event.key !== ' ')) return;
  event.preventDefault();
  enlarge(event.target);
});
picture.addEventListener('click', () => picture.close());
themeButton.addEventListener('click', () => siteTheme.toggle());
siteTheme.changed = showTheme;
window.addEventListener('popstate', () => {
  picture.close();
  showRoute();
  syncSearchView();
});
window.addEventListener('scroll', markSoon, { passive: true });
window.addEventListener('resize', markSoon);
menu.addEventListener('click', () => toggleMenu(menu.getAttribute('aria-expanded') !== 'true'));
byId('return-to-chapter').addEventListener('click', () => history.back());
document.addEventListener('keydown', event => {
  if ((event.ctrlKey || event.metaKey) && event.key.toLowerCase() === 'k') {
    event.preventDefault();
    toggleMenu(false);
    query.focus();
  } else if (event.key === 'Escape') toggleMenu(false);
});
byId('search').addEventListener('submit', event => {
  event.preventDefault();
  const term = query.value.trim();
  if (!term) return;
  if (history.state?.wikiSearch) history.replaceState({ wikiSearch: term }, '');
  else history.pushState({ wikiSearch: term }, '');
  toggleMenu(false);
  syncSearchView();
  window.scrollTo(0, 0);
  searchView.focus({ preventScroll: true });
});
retry.addEventListener('click', prepareSearch);
more.addEventListener('click', () => {
  const previousLimit = limit;
  limit += pageSize;
  showResults();
  results.children[previousLimit]?.querySelector('a')?.focus();
});

async function init() {
  setLanguage();
  article.replaceChildren(element('p', translations[active.language].loading, 'loading'));
  try {
    pages = new Map((await loadPages()).map(page => [page.id, page]));
    await showRoute();
  } catch {
    message(translations[active.language].loadError, init);
  }
}

init();
syncSearchView();
if (!history.state?.wikiSearch && new URLSearchParams(location.search).has('search')) query.focus();
