// Loaded before the page is drawn, so a chosen theme never flashes the other one.
const siteTheme = (() => {
  const system = matchMedia('(prefers-color-scheme: dark)');
  const root = document.documentElement;
  const colors = [...document.querySelectorAll('meta[name="theme-color"]')];
  const automatic = colors.map(meta => meta.content);
  const theme = { changed() {}, dark: () => (root.dataset.theme ?? (system.matches ? 'dark' : 'light')) === 'dark' };

  function read() {
    try { return localStorage.getItem('theme'); } catch { return null; }
  }
  function apply(choice) {
    if (choice === 'dark' || choice === 'light') root.dataset.theme = choice;
    else delete root.dataset.theme;
    colors.forEach((meta, i) => { meta.content = root.dataset.theme ? automatic[theme.dark() ? 1 : 0] : automatic[i]; });
    theme.changed();
  }
  // Choosing what the system shows anyway returns to automatic.
  theme.toggle = () => {
    const dark = !theme.dark();
    const choice = dark === system.matches ? null : dark ? 'dark' : 'light';
    try {
      if (choice) localStorage.setItem('theme', choice);
      else localStorage.removeItem('theme');
    } catch { /* private mode: only for this visit */ }
    apply(choice);
  };
  system.addEventListener('change', () => theme.changed());
  addEventListener('storage', event => { if (event.key === 'theme') apply(read()); });
  apply(read());
  return theme;
})();
