import { StrictMode } from 'react'
import { createRoot } from 'react-dom/client'
import { App } from './app.tsx'
import { askUrl, canAsk } from './ask/address.ts'
import { createChat } from './ask/chat.ts'
import { resolveBrokerUrl } from './connection/broker-url.ts'
import { openTransport } from './connection/mqtt-transport.ts'
import './index.css'
import { watchKeyboard } from './keyboard.ts'
import { createSession } from './session/session.ts'
import { clearTeamCode, loadTeamCode, saveTeamCode } from './session/storage.ts'
import { createTabs } from './session/tabs.ts'
import { createVisibility } from './session/visibility.ts'
import { applyLanguage, loadLanguage } from './text/language.ts'

// vite.config.ts stops the build when this ID is not valid.
const deviceId = import.meta.env.VITE_AURA_DEVICE_ID || 'aura-01'

const stores = { tab: () => window.sessionStorage, device: () => window.localStorage }

const session = createSession({
  brokerUrl: resolveBrokerUrl(import.meta.env.VITE_MQTT_URL, window.location),
  deviceId,
  stores,
  openTransport,
  now: () => Date.now(),
  tabs: createTabs(),
  visibility: createVisibility(),
})

// It gets the room to read, and nothing that could send to the device.
const chat = createChat({
  url: askUrl(import.meta.env.MODE),
  available: canAsk(window.location),
  fetch: (input, init) => window.fetch(input, init),
  now: () => Date.now(),
  codes: {
    load: () => loadTeamCode(stores),
    save: (code) => saveTeamCode(stores, code),
    clear: () => clearTeamCode(stores),
  },
  live: () => {
    const snapshot = session.getSnapshot()
    if (snapshot.screen !== 'room') return null
    return { device: snapshot.device, connected: snapshot.connection === 'connected' }
  },
})

// Only `vite build --mode android` keeps this part. Every other build drops it, and the packages with it.
if (import.meta.env.MODE === 'android') {
  void import('./native/android.ts').then(({ startAndroid }) => {
    startAndroid(() => session.getSnapshot().screen === 'room')
  })
}

applyLanguage(loadLanguage())
// Before the first page, so that it hears of a new window height before the page does.
watchKeyboard()
createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <App session={session} deviceId={deviceId} chat={chat} />
  </StrictMode>,
)
