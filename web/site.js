/* Lifepad project page: language, screenshots in the page's language, the section menu, the live demo and the screenshot viewer. */
(() => {
  const root = document.documentElement;
  const demo = document.getElementById('demo-frame');
  let players = '4';

  const stored = () => {
    try { return localStorage.getItem('lifepad-site-lang'); } catch (e) { return null; }
  };
  const remember = lang => {
    try { localStorage.setItem('lifepad-site-lang', lang); } catch (e) { /* not remembered in a private window */ }
  };

  // Every screenshot opens in the viewer, so each one becomes a button that a keyboard can reach.
  const shots = [...document.querySelectorAll('img.shot')].map(img => {
    const button = document.createElement('button');
    button.type = 'button';
    button.className = 'shot-btn';
    img.replaceWith(button);
    button.append(img);
    return button;
  });

  // The caption next to a screenshot names it; without one, its alt text does.
  function shotName(img, lang) {
    const box = img.closest('figure') || img.closest('.device')?.parentElement;
    const caption = box?.querySelector('figcaption, .caption');
    const text = caption?.querySelector(`[lang="${lang}"]`)?.textContent || caption?.textContent || img.alt;
    return text.trim();
  }

  function showDemo() {
    if (demo) demo.src = `guide.html?demo=${players}${root.dataset.ui === 'es' ? '&lang=es' : ''}`;
  }

  function setLang(lang, save) {
    root.dataset.ui = lang;
    root.lang = lang;
    document.querySelectorAll('.langs button').forEach(b => b.setAttribute('aria-pressed', String(b.dataset.lang === lang)));
    document.querySelectorAll('img[data-shot]').forEach(img => { img.src = `img/shots/${img.dataset.shot}-${lang}.webp`; });
    shots.forEach(button => {
      button.setAttribute('aria-label', `${lang === 'es' ? 'Ampliar' : 'Enlarge'}: ${shotName(button.querySelector('img'), lang)}`);
    });
    document.title = lang === 'es' ? 'Lifepad: contador de vidas para Magic' : 'Lifepad: a life counter for Magic';
    if (save) remember(lang);
    showDemo();
  }

  document.querySelectorAll('.langs button').forEach(b => b.addEventListener('click', () => setLang(b.dataset.lang, true)));
  document.querySelectorAll('[data-players]').forEach(b => b.addEventListener('click', () => {
    players = b.dataset.players;
    document.querySelectorAll('[data-players]').forEach(o => o.setAttribute('aria-pressed', String(o === b)));
    showDemo();
  }));

  // Section menu on narrow screens.
  const header = document.querySelector('.top');
  const menuButton = header.querySelector('.menu-btn');
  const setMenu = open => {
    header.classList.toggle('menu-open', open);
    menuButton.setAttribute('aria-expanded', String(open));
  };
  menuButton.addEventListener('click', () => setMenu(!header.classList.contains('menu-open')));
  header.querySelectorAll('.nav a').forEach(a => a.addEventListener('click', () => setMenu(false)));
  document.addEventListener('keydown', e => {
    if (e.key === 'Escape' && header.classList.contains('menu-open')) {
      setMenu(false);
      menuButton.focus();
    }
  });
  matchMedia('(min-width: 981px)').addEventListener('change', e => { if (e.matches) setMenu(false); });

  // Screenshot viewer: a modal dialog, so focus moves into it, Escape closes it and focus goes back to the screenshot.
  const viewer = document.getElementById('lightbox');
  const big = viewer.querySelector('img');
  let opener = null;
  shots.forEach(button => button.addEventListener('click', () => {
    const img = button.querySelector('img');
    opener = button;
    big.src = img.src;
    big.alt = shotName(img, root.dataset.ui);
    viewer.showModal();
  }));
  viewer.addEventListener('click', () => viewer.close());
  viewer.addEventListener('close', () => { if (opener) opener.focus(); });

  const saved = stored();
  setLang(saved === 'es' || saved === 'en' ? saved : (navigator.language || '').toLowerCase().startsWith('es') ? 'es' : 'en', false);
})();
