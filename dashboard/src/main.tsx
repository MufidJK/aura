import { StrictMode } from 'react'
import { createRoot } from 'react-dom/client'
import { App } from './app.tsx'
import { resolveBrokerUrl } from './connection/broker-url.ts'
import { openTransport } from './connection/mqtt-transport.ts'
import './index.css'
import { createSession } from './session/session.ts'
import { createTabs } from './session/tabs.ts'
import { createVisibility } from './session/visibility.ts'

// vite.config.ts stops the build when this ID is not valid.
const deviceId = import.meta.env.VITE_AURA_DEVICE_ID || 'aura-01'

const session = createSession({
  brokerUrl: resolveBrokerUrl(import.meta.env.VITE_MQTT_URL, window.location),
  deviceId,
  stores: { tab: () => window.sessionStorage, device: () => window.localStorage },
  openTransport,
  now: () => Date.now(),
  tabs: createTabs(),
  visibility: createVisibility(),
})

// Only `vite build --mode android` keeps this part. Every other build drops it, and the packages with it.
if (import.meta.env.MODE === 'android') {
  void import('./native/android.ts').then(({ startAndroid }) => {
    startAndroid(() => session.getSnapshot().screen === 'room')
  })
}

createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <App session={session} deviceId={deviceId} />
  </StrictMode>,
)
