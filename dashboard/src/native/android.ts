import { App } from '@capacitor/app'
import { SystemBars, SystemBarsStyle } from '@capacitor/core'

/** The names of Capacitor say how the background is, not the icons on it. */
const BAR_STYLE = { light: SystemBarsStyle.Light, dark: SystemBarsStyle.Dark }

/**
 * What a browser does for the page and an Android app has to do itself. Only the app loads this
 * file: see main.tsx.
 */
export function startAndroid(isSignedIn: () => boolean): void {
  // theme.ts and theme.js write the chosen theme in the page. "Sistem" is no value: Android decides.
  const root = document.documentElement
  const colorBars = () => {
    const theme = root.dataset.theme
    const style = theme === 'light' || theme === 'dark' ? BAR_STYLE[theme] : SystemBarsStyle.Default
    void SystemBars.setStyle({ style })
  }
  colorBars()
  new MutationObserver(colorBars).observe(root, { attributeFilter: ['data-theme'] })

  // On the first page, "back" leaves the app and keeps it open in the background, like other apps.
  // Also on the login page: after a logout, the pages before it still are in the history.
  void App.addListener('backButton', ({ canGoBack }) => {
    if (canGoBack && isSignedIn()) window.history.back()
    else void App.minimizeApp()
  })
}
