import { beforeEach, describe, expect, test } from 'vitest'
import type { BrokerUrl } from '../connection/broker-url.ts'
import type { TransportListeners, TransportOptions } from '../connection/transport.ts'
import * as fx from '../contract/fixtures.ts'
import { createSession } from './session.ts'
import { loadLogin, saveLogin, type LoginStores } from './storage.ts'

const login = { email: 'member@example.com', password: 'example-only' }
const memoryStore = () => {
  const items = new Map<string, string>()
  return {
    getItem: (key: string) => items.get(key) ?? null,
    setItem: (key: string, value: string) => void items.set(key, value),
    removeItem: (key: string) => void items.delete(key),
  }
}

let links: { options: TransportOptions; on: TransportListeners; open: boolean }[]
let stores: LoginStores
let now: number
beforeEach(() => {
  links = []
  const tab = memoryStore()
  const device = memoryStore()
  stores = { tab: () => tab, device: () => device }
  now = 1000
})

function create(brokerUrl: BrokerUrl = { ok: true, url: 'ws://localhost:9001/' }) {
  return createSession({
    brokerUrl,
    deviceId: 'aura-01',
    stores,
    now: () => now,
    openTransport: (options, on) => {
      const link = { options, on, open: true }
      links.push(link)
      on.onState('connecting')
      return { disconnect: () => void (link.open = false) }
    },
  })
}
const send = (topic: string, body: object, retained = false) =>
  links.at(-1)!.on.onMessage(`aura/aura-01/${topic}`, new TextEncoder().encode(JSON.stringify(body)), retained)

describe('login', () => {
  test('without a saved login, start shows the form and opens nothing', () => {
    const session = create()
    session.start()
    expect(session.getSnapshot()).toEqual({ screen: 'login', busy: false, error: null })
    expect(links).toEqual([])
  })
  test('the room opens, and the login is saved, only when the broker accepts', () => {
    const session = create()
    session.start()
    session.login(login, false)
    expect(session.getSnapshot()).toEqual({ screen: 'login', busy: true, error: null })
    expect(loadLogin(stores)).toBeNull()
    expect(links[0]!.options).toEqual({
      url: 'ws://localhost:9001/',
      deviceId: 'aura-01',
      username: login.email,
      password: login.password,
    })
    links[0]!.on.onState('connected')
    expect(session.getSnapshot()).toMatchObject({ screen: 'room', connection: 'connected', connectedAt: 1000 })
    expect(loadLogin(stores)).toEqual(login)
  })
  test.each(['refused', 'unreachable'] as const)('%s goes back to the form and saves nothing', (state) => {
    const session = create()
    session.start()
    session.login(login, true)
    links[0]!.on.onState(state)
    expect(session.getSnapshot()).toEqual({ screen: 'login', busy: false, error: state })
    expect(loadLogin(stores)).toBeNull()
    expect(links[0]!.open).toBe(false)
  })
  test('a broker address that is not allowed opens nothing', () => {
    const session = create({ ok: false, reason: 'not_encrypted' })
    session.start()
    session.login(login, false)
    expect(session.getSnapshot()).toEqual({ screen: 'login', busy: false, error: 'address' })
    expect(links).toEqual([])
  })
  test('a second press while busy is ignored', () => {
    const session = create()
    session.start()
    session.login(login, false)
    session.login(login, false)
    expect(links).toHaveLength(1)
  })
})

describe('saved login', () => {
  beforeEach(() => saveLogin(stores, login, false))
  test('goes straight to the room', () => {
    const session = create()
    session.start()
    expect(session.getSnapshot()).toMatchObject({ screen: 'room', connection: 'connecting' })
  })
  test('stays in the room while the broker cannot be reached', () => {
    const session = create()
    session.start()
    links[0]!.on.onState('unreachable')
    expect(session.getSnapshot()).toMatchObject({ screen: 'room', connection: 'unreachable' })
    expect(loadLogin(stores)).toEqual(login)
  })
  test('is cleared when the broker refuses it', () => {
    const session = create()
    session.start()
    links[0]!.on.onState('refused')
    expect(session.getSnapshot()).toEqual({ screen: 'login', busy: false, error: 'refused' })
    expect(loadLogin(stores)).toBeNull()
  })
  test('start, stop, start (React strict mode) leaves one open connection', () => {
    const session = create()
    session.start()
    session.stop()
    session.start()
    expect(links.map((link) => link.open)).toEqual([false, true])
    links[0]!.on.onState('refused')
    expect(session.getSnapshot()).toMatchObject({ screen: 'room' })
    expect(loadLogin(stores)).toEqual(login)
  })
})

describe('in the room', () => {
  function room() {
    const session = create()
    session.start()
    session.login(login, true)
    links[0]!.on.onState('connected')
    const device = () => {
      const snapshot = session.getSnapshot()
      if (snapshot.screen !== 'room') throw new Error('not in the room')
      return snapshot.device
    }
    return { session, device }
  }
  test('messages reach the device state with their arrival time', () => {
    const { device } = room()
    now = 5000
    send('telemetry', fx.telemetry)
    expect(device().telemetry).toEqual({ body: fx.telemetry, receivedAt: 5000 })
  })
  test('a broken message is counted and changes nothing else', () => {
    const { device } = room()
    send('telemetry', { v: 1 })
    expect(device()).toMatchObject({ telemetry: null, rejected: 1 })
  })
  test('listeners are told', () => {
    const { session } = room()
    let calls = 0
    const stopListening = session.subscribe(() => calls++)
    send('status', fx.online, true)
    stopListening()
    send('status', fx.offline)
    expect(calls).toBe(1)
  })
  test('when the connection is lost, the device is unknown but the values stay', () => {
    const { session, device } = room()
    send('status', fx.online, true)
    send('telemetry', fx.telemetry)
    links[0]!.on.onState('reconnecting')
    expect(session.getSnapshot()).toMatchObject({ connection: 'reconnecting' })
    expect(device().status).toBeNull()
    expect(device().telemetry).not.toBeNull()
  })
  test('logout clears the login and ends the connection', () => {
    const { session } = room()
    session.logout()
    expect(session.getSnapshot()).toEqual({ screen: 'login', busy: false, error: null })
    expect(loadLogin(stores)).toBeNull()
    expect(links[0]!.open).toBe(false)
  })
  test('the next member does not see the data of the last one', () => {
    const { session, device } = room()
    send('telemetry', fx.telemetry)
    session.logout()
    session.login(login, false)
    links[1]!.on.onState('connected')
    expect(device().telemetry).toBeNull()
  })
})

test('the password is in no snapshot', () => {
  const session = create()
  session.start()
  session.login(login, false)
  const seen = [session.getSnapshot()]
  links[0]!.on.onState('connected')
  seen.push(session.getSnapshot())
  expect(JSON.stringify(seen)).not.toContain(login.password)
})
