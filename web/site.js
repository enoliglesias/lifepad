/* Lifepad project page: language, screenshots in the page's language, the live demo and the lightbox. */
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

  function showDemo() {
    if (demo) demo.src = `guide.html?demo=${players}${root.dataset.ui === 'es' ? '&lang=es' : ''}`;
  }

  function setLang(lang, save) {
    root.dataset.ui = lang;
    root.lang = lang;
    document.querySelectorAll('.langs button').forEach(b => b.setAttribute('aria-pressed', String(b.dataset.lang === lang)));
    document.querySelectorAll('img[data-shot]').forEach(img => { img.src = `img/shots/${img.dataset.shot}-${lang}.webp`; });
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

  const lightbox = document.getElementById('lightbox');
  const big = lightbox.querySelector('img');
  document.addEventListener('click', e => {
    const shot = e.target.closest('.shot');
    if (shot) {
      big.src = shot.src;
      big.alt = shot.alt;
      lightbox.classList.add('on');
    }
  });
  lightbox.addEventListener('click', () => lightbox.classList.remove('on'));
  document.addEventListener('keydown', e => { if (e.key === 'Escape') lightbox.classList.remove('on'); });

  const saved = stored();
  setLang(saved === 'es' || saved === 'en' ? saved : (navigator.language || '').toLowerCase().startsWith('es') ? 'es' : 'en', false);
})();
