// Sets the saved theme before the first paint. The page may run no inline script, so this is a
// file. It does the same as applyTheme() in src/theme.ts, and theme.test.tsx compares the two.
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
