// Sets the saved theme and language before the first paint. The page may run no inline script, so
// this is a file. It does the same as applyTheme() in src/theme.ts and applyLanguage() in
// src/text/language.ts, and the tests compare them.
;(() => {
  try {
    // Indonesian is what index.html already says.
    if (localStorage.getItem('aura.language') === 'en') document.documentElement.lang = 'en'
  } catch {
    // Storage is blocked: the page stays Indonesian.
  }
})()

;(() => {
  let theme = null
  try {
    theme = localStorage.getItem('aura.theme')
  } catch {
    // Storage is blocked: the system decides.
  }
  if (theme !== 'light' && theme !== 'dark') return
  document.documentElement.dataset.theme = theme
  document.querySelector('meta[name="color-scheme"]')?.setAttribute('content', theme)
  for (const tag of document.querySelectorAll('meta[name="theme-color"]')) {
    tag.setAttribute('media', tag.dataset.scheme === theme ? 'all' : 'not all')
  }
})()
