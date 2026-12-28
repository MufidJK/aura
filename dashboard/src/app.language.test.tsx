import { act, cleanup, fireEvent, render, screen, within } from '@testing-library/react'
import { afterEach, beforeEach, expect, test, vi } from 'vitest'
import { App } from './app.tsx'
import { testChat } from './ask/test-chat.ts'
import type { TransportListeners } from './connection/transport.ts'
import * as fx from './contract/fixtures.ts'
import { createSession } from './session/session.ts'
import { applyLanguage, loadLanguage } from './text/language.ts'

beforeEach(() => {
  vi.useFakeTimers()
  vi.setSystemTime(new Date(2026, 11, 23, 9, 12))
  window.location.hash = '#kamar'
})
afterEach(() => {
  cleanup()
  vi.useRealTimers()
  vi.restoreAllMocks()
  window.location.hash = ''
  localStorage.clear()
  sessionStorage.clear()
  applyLanguage('id')
})

function start() {
  let listeners: TransportListeners | null = null
  const publish = vi.fn(() => ({ withdraw: () => {} }))
  const disconnect = vi.fn()
  const session = createSession({
    brokerUrl: { ok: true, url: 'ws://localhost:9001/' },
    deviceId: 'aura-01',
    stores: { tab: () => window.sessionStorage, device: () => window.localStorage },
    now: () => Date.now(),
    tabs: { tellLogout: () => {}, onLogout: () => () => {} },
    visibility: { isVisible: () => true, onChange: () => () => {} },
    openTransport: (_options, on) => {
      listeners = on
      return { publish, disconnect }
    },
  })
  const view = render(<App session={session} deviceId="aura-01" chat={testChat()} />)
  const send = (topic: string, body: object, retained = false) =>
    act(() => listeners!.onMessage(`aura/aura-01/${topic}`, new TextEncoder().encode(JSON.stringify(body)), retained))
  const logIn = () => {
    act(() => session.login({ email: 'member@example.com', password: 'example-only' }, false))
    act(() => listeners!.onState('connected'))
    send('status', fx.online, true)
  }
  const goTo = (hash: string) =>
    act(() => {
      window.location.hash = hash
      window.dispatchEvent(new HashChangeEvent('hashchange'))
    })
  return { ...view, send, logIn, goTo, publish, disconnect }
}

const acButton = () => within(screen.getByRole('region', { name: /AC/ })).getByRole('button')
const choose = (name: string) => fireEvent.click(screen.getByRole('radio', { name }))

test('a change of language keeps the login, the page, the events, and a command on its way', () => {
  const app = start()
  app.logIn()
  app.send('state', fx.state, true)
  app.send('telemetry', fx.telemetry)
  app.send('event', fx.autoOff)
  fireEvent.click(acButton())
  expect(acButton().textContent).toBe('Mengirim')
  const published = app.publish.mock.calls.length

  app.goTo('#pengaturan')
  choose('English')

  expect(window.location.hash).toBe('#pengaturan')
  expect(document.documentElement.lang).toBe('en')
  expect(screen.getByRole('heading', { level: 1 }).textContent).toBe('Settings')
  expect(screen.getByText('member@example.com')).toBeDefined()
  expect(app.disconnect).not.toHaveBeenCalled()
  expect(app.publish.mock.calls.length).toBe(published)

  app.goTo('#kamar')
  expect(acButton().textContent).toBe('Sending')
  expect(screen.getByText('AC turned off automatically, room empty for 15 minutes')).toBeDefined()
})

test('the choice stays after a logout and a reload, and it applies to the login page', () => {
  const first = start()
  first.logIn()
  first.goTo('#pengaturan')
  choose('English')
  fireEvent.click(screen.getByRole('button', { name: 'Log out' }))
  expect(screen.getByRole('button', { name: 'Log in' })).toBeDefined()
  expect(screen.getByLabelText('AURA password')).toBeDefined()
  expect(localStorage.getItem('aura.language')).toBe('en')

  // A reload: the page starts with nothing in memory and reads the choice again, like main.tsx.
  first.unmount()
  applyLanguage('id')
  applyLanguage(loadLanguage())
  start()
  expect(screen.getByRole('button', { name: 'Log in' })).toBeDefined()
})

test('blocked storage does not break the page, and the choice works until it is closed', () => {
  vi.spyOn(window, 'localStorage', 'get').mockImplementation(() => {
    throw new Error('blocked')
  })
  const app = start()
  app.logIn()
  app.goTo('#pengaturan')
  choose('English')
  expect(screen.getByRole('heading', { level: 1 }).textContent).toBe('Settings')
  app.goTo('#kamar')
  app.goTo('#pengaturan')
  expect(screen.getByRole('radio', { name: 'English' }).getAttribute('aria-checked')).toBe('true')
})
