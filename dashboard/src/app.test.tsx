import { act, cleanup, render, screen } from '@testing-library/react'
import { afterEach, beforeEach, expect, test, vi } from 'vitest'
import { App } from './app.tsx'
import { testChat } from './ask/test-chat.ts'
import type { TransportListeners } from './connection/transport.ts'
import * as fx from './contract/fixtures.ts'
import { createSession } from './session/session.ts'

beforeEach(() => {
  vi.useFakeTimers()
  window.location.hash = '#radar'
})
afterEach(() => {
  cleanup()
  vi.useRealTimers()
  window.location.hash = ''
})

test('60 live radar messages draw the Radar page, and not the app around it', () => {
  let on: TransportListeners | null = null
  const session = createSession({
    brokerUrl: { ok: true, url: 'ws://localhost:9001/' },
    deviceId: 'aura-01',
    stores: { tab: () => window.sessionStorage, device: () => window.localStorage },
    now: () => Date.now(),
    tabs: { tellLogout: () => {}, onLogout: () => () => {} },
    visibility: { isVisible: () => true, onChange: () => () => {} },
    openTransport: (_options, listeners) => {
      on = listeners
      return { publish: () => ({ withdraw: () => {} }), disconnect: () => {} }
    },
  })
  const send = (topic: string, body: object, retained = false) =>
    act(() => on!.onMessage(`aura/aura-01/${topic}`, new TextEncoder().encode(JSON.stringify(body)), retained))
  // React asks for it in every render of App.
  const getSnapshot = vi.fn(session.getSnapshot)
  render(<App session={{ ...session, getSnapshot }} deviceId="aura-01" chat={testChat()} />)
  act(() => session.login({ email: 'member@example.com', password: 'example-only' }, false))
  act(() => on!.onState('connected'))
  send('status', fx.online, true)
  send('radar/setup', fx.radarSetup, true)

  const distance = () => screen.getByRole('region', { name: 'Jarak dari alat' }).textContent
  getSnapshot.mockClear()
  const seen = new Set<string | null>()
  for (let i = 1; i <= 60; i++) {
    // Only the date: the clock of the app ticks once per second and draws it, with or without a radar.
    vi.setSystemTime(Date.now() + 1000)
    send('radar/live', { ...fx.radarLive, still_cm: 100 + i })
    seen.add(distance())
  }
  expect(seen.size).toBe(60)
  expect(getSnapshot).not.toHaveBeenCalled()

  send('telemetry', fx.telemetry)
  expect(getSnapshot).toHaveBeenCalled()
})
