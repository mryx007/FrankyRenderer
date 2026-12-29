import MarkdownIt from './vendor/markdown-it-15.0.3.min.mjs';
import { headingSlug, wikiUrl } from './search.js?v=10';

const markdown = new MarkdownIt({ html: true });
const expectedTag = /<\/?(?:details|summary)>|<a id="([\p{L}\p{N}_-]+)">|<\/a>/gu;

// Wiki HTML is limited to named anchors and collapsible sections. Escape everything else.
function renderWikiTags(tokens, index) {
  const source = tokens[index].content;
  const escape = markdown.utils.escapeHtml;
  let result = '';
  let last = 0;
  for (const tag of source.matchAll(expectedTag)) {
    result += escape(source.slice(last, tag.index));
    result += tag[1] ? `<a id="doc-${tag[1]}">` : tag[0];
    last = tag.index + tag[0].length;
  }
  return result + escape(source.slice(last));
}

markdown.renderer.rules.html_block = renderWikiTags;
markdown.renderer.rules.html_inline = renderWikiTags;

markdown.renderer.rules.heading_open = (tokens, index, options, env, renderer) => {
  const text = tokens[index + 1].children?.map(token => token.content || '').join('') ?? '';
  const slug = headingSlug(text, env.slugs);
  if (slug) tokens[index].attrSet('id', `doc-${slug}`);
  return renderer.renderToken(tokens, index, options);
};

// A bold line right above a picture is its title.
markdown.core.ruler.push('picture_title', state => {
  const { tokens } = state;
  const parts = token => (token.children ?? []).filter(child => child.type !== 'text' || child.content);
  for (let index = 0; index + 4 < tokens.length; index++) {
    const line = parts(tokens[index + 1]);
    const next = parts(tokens[index + 4]);
    if (tokens[index].type === 'paragraph_open' && line.at(0)?.type === 'strong_open'
      && line.findIndex(token => token.type === 'strong_close') === line.length - 1
      && next.length === 1 && next[0].type === 'image') tokens[index].attrSet('class', 'picture-title');
  }
});

// A table row holding only a picture shows it across the table, under the row above.
markdown.core.ruler.push('picture_row', state => {
  const { tokens } = state;
  for (let index = tokens.length - 1; index >= 0; index--) {
    if (tokens[index].type !== 'tr_open') continue;
    const end = tokens.findIndex((token, at) => at > index && token.type === 'tr_close');
    const cells = tokens.slice(index, end).filter(token => token.type === 'inline');
    if (cells.length < 2 || cells[0].children?.length !== 1 || cells[0].children[0].type !== 'image'
      || cells.slice(1).some(cell => cell.content)) continue;
    tokens[index].attrSet('class', 'picture-row');
    tokens[index + 1].attrSet('colspan', String(cells.length));
    tokens.splice(index + 4, end - index - 4);
  }
});

// Wiki pictures lie beside the pages. Their size is part of the file name, so links
// to a section land in the right place before the pictures have loaded.
markdown.renderer.rules.image = (tokens, index, options, env, renderer) => {
  const token = tokens[index];
  const source = token.attrGet('src') ?? '';
  const size = source.match(/^images\/.*-(\d+)x(\d+)\.webp$/);
  if (size) {
    token.attrSet('src', `wiki/${source}`);
    token.attrSet('width', size[1]);
    token.attrSet('height', size[2]);
    token.attrSet('loading', 'lazy');
    token.attrSet('role', 'button');
    token.attrSet('tabindex', '0');
  }
  token.attrSet('alt', renderer.renderInlineAsText(token.children ?? [], options, env));
  return renderer.renderToken(tokens, index, options);
};

export function renderMarkdown(source) {
  const content = source.trim()
    .replace(/^(?:\[English\]|\*\*English\*\*)[^\n]*\n+/, '')
    .replace(/^\[(?:Home|Startseite|首页|Главная)\]\([^)]+\) · \[(?:Using the menu|Menü bedienen|使用菜单|Работа с меню)\][^\n]*\n+/, '');
  return markdown.render(content, { slugs: new Map() });
}

export function resolveWikiLink(href, pageId, knownPages) {
  const local = href.startsWith(wikiUrl) ? href.slice(wikiUrl.length) : href;
  const [name, encoded] = local.split('#', 2);
  const target = name.replace(/\.md$/, '') || pageId;
  if (!knownPages.has(target)) return null;
  let anchor = '';
  try { anchor = decodeURIComponent(encoded || ''); } catch { return null; }
  return { id: target, anchor };
}
