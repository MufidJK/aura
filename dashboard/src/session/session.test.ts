import { afterEach, beforeEach, describe, expect, test, vi } from 'vitest'
import type { BrokerUrl } from '../connection/broker-url.ts'
import type { TransportListeners, TransportOptions } from '../connection/transport.ts'
import * as fx from '../contract/fixtures.ts'
import { ANSWER_MS } from '../device/control.ts'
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

interface Published {
  kind: string
  body: Record<string, unknown>
  withdrawn: boolean
}
interface Link {
  options: TransportOptions
  on: TransportListeners
  open: boolean
  /** False: the transport refuses to publish, like a socket that is gone. */
  writable: boolean
  published: Published[]
}
let links: Link[]
let tabs: { told: number; hear: (() => void) | null }
let stores: LoginStores
let now: number
beforeEach(() => {
  links = []
  const tab = memoryStore()
  const device = memoryStore()
  stores = { tab: () => tab, device: () => device }
  now = 1000
  tabs = { told: 0, hear: null }
})

function create(brokerUrl: BrokerUrl = { ok: true, url: 'ws://localhost:9001/' }) {
  return createSession({
    brokerUrl,
    deviceId: 'aura-01',
    stores,
    now: () => now,
    tabs: {
      tellLogout: () => void tabs.told++,
      onLogout: (listener) => {
        tabs.hear = listener
        return () => void (tabs.hear = null)
      },
    },
    openTransport: (options, on) => {
      const link: Link = { options, on, open: true, writable: true, published: [] }
      links.push(link)
      on.onState('connecting')
      return {
        publish: (kind, payload) => {
          if (!link.writable) return null
          const message = { kind, body: JSON.parse(payload), withdrawn: false }
          link.published.push(message)
          return { withdraw: () => void (message.withdrawn = true) }
        },
        disconnect: () => void (link.open = false),
      }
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

/** A room with a device that is online, an AC that is off, and time that the test moves. */
function control(ac: object = { power: 'off' }) {
  const session = create()
  session.start()
  session.login(login, true)
  links[0]!.on.onState('connected')
  send('status', fx.online, true)
  send('state', { ...fx.state, ac: { ...fx.state.ac, ...ac } }, true)
  send('config/current', fx.currentConfig, true)
  const room = () => {
    const snapshot = session.getSnapshot()
    if (snapshot.screen !== 'room') throw new Error('not in the room')
    return snapshot
  }
  const published = () => links.at(-1)!.published
  const answer = (body: object) => send('cmd/result', { v: 1, id: published().at(-1)!.body.id, ...body })
  const pass = (ms: number) => {
    now += ms
    vi.advanceTimersByTime(ms)
  }
  const acIs = (power: string) => send('state', { ...fx.state, ac: { ...fx.state.ac, power, source: 'app' } })
  return { session, room, published, answer, pass, acIs }
}

describe('AC commands', () => {
  beforeEach(() => void vi.useFakeTimers())
  afterEach(() => {
    expect(vi.getTimerCount()).toBe(0)
    vi.useRealTimers()
  })

  test('one press is one message on cmd, and the state does not change by itself', () => {
    const { session, room, published, answer, acIs } = control()
    session.sendAc('on')
    expect(published()).toEqual([
      { kind: 'cmd', body: { v: 1, id: expect.stringMatching(/^c-[0-9a-f]{16}$/), type: 'ac_set', power: 'on' }, withdrawn: false },
    ])
    expect(room().command).toMatchObject({ phase: 'sending', power: 'on' })
    expect(room().device.ac?.body.ac.power).toBe('off')
    answer({ ok: true })
    expect(room().command).toMatchObject({ phase: 'settling' })
    acIs('on')
    expect(room().command).toMatchObject({ phase: 'accepted', at: now })
  })
  test('a double press, or a press in the other direction, sends nothing more', () => {
    const { session, published, answer, acIs, pass } = control({ power: 'unknown' })
    session.sendAc('on')
    session.sendAc('on')
    session.sendAc('off')
    expect(published()).toHaveLength(1)
    answer({ ok: true })
    session.sendAc('off')
    expect(published()).toHaveLength(1)
    acIs('on')
    // The second half of a slow double tap.
    session.sendAc('off')
    expect(published()).toHaveLength(1)
    pass(2000)
    session.sendAc('off')
    expect(published()).toHaveLength(2)
    answer({ ok: false })
  })
  test('a stale screen cannot send during the countdown, but "off" goes out', () => {
    const { session, published, pass, answer } = control()
    send('state', { ...fx.state, compressor_wait_s: 180, ac: { ...fx.state.ac, power: 'unknown' } })
    pass(179_000)
    session.sendAc('on')
    expect(published()).toHaveLength(0)
    session.sendAc('off')
    expect(published()).toHaveLength(1)
    answer({ ok: false })
    pass(1000)
    session.sendAc('on')
    expect(published()).toHaveLength(2)
    answer({ ok: false })
  })
  test('device offline: nothing is sent', () => {
    const { session, room, published } = control()
    send('status', fx.offline)
    session.sendAc('on')
    expect(published()).toEqual([])
    expect(room().command).toBeNull()
  })
  test('the connection is gone: nothing is sent, and it says so', () => {
    const { session, room, published } = control()
    links[0]!.on.onState('reconnecting')
    session.sendAc('on')
    expect(published()).toEqual([])
    expect(room().command).toEqual({ phase: 'not_sent', power: 'on' })
  })
  test('the transport cannot send: not sent, and no waiting', () => {
    const { session, room } = control()
    links[0]!.writable = false
    session.sendAc('on')
    expect(room().command).toEqual({ phase: 'not_sent', power: 'on' })
  })
  test('refused: the reason, and the button is locked for that time', () => {
    const { session, room, published, answer, pass } = control({ power: 'on' })
    session.sendAc('off')
    answer({ ok: false, reason: 'too_fast', retry_after_s: 2 })
    expect(room().command).toMatchObject({ phase: 'refused', reason: 'too_fast', retryAfterS: 2 })
    pass(1000)
    session.sendAc('off')
    expect(published()).toHaveLength(1)
    pass(1000)
    session.sendAc('off')
    expect(published()).toHaveLength(2)
    answer({ ok: false })
  })
  test('no answer in 10 s: unknown, the message is withdrawn, and nothing is tried again', () => {
    const { session, room, published, pass } = control()
    session.sendAc('on')
    pass(ANSWER_MS - 1)
    expect(room().command).toMatchObject({ phase: 'sending' })
    pass(1)
    expect(room().command).toMatchObject({ phase: 'unknown' })
    expect(published()).toMatchObject([{ withdrawn: true }])
    pass(600_000)
    expect(published()).toHaveLength(1)
  })
  test('the 10 s start with the press, not with the answer', () => {
    const { session, room, answer, pass } = control()
    session.sendAc('on')
    pass(9000)
    answer({ ok: true })
    pass(1000)
    expect(room().command).toMatchObject({ phase: 'accepted' })
  })
  test('a late answer replaces "unknown"', () => {
    const { session, room, answer, pass } = control()
    session.sendAc('on')
    pass(ANSWER_MS)
    answer({ ok: false, reason: 'no_code' })
    expect(room().command).toMatchObject({ phase: 'refused', reason: 'no_code' })
  })
  test('the answer to another member changes nothing', () => {
    const { session, room, answer } = control()
    session.sendAc('on')
    send('cmd/result', { v: 1, id: 'c-other', ok: false, reason: 'no_code' })
    expect(room().command).toMatchObject({ phase: 'sending' })
    answer({ ok: false })
    expect(room().command).toMatchObject({ phase: 'refused', reason: null })
  })
  test('the connection closes in between: unknown, never "not sent", and nothing after the reconnect', () => {
    const { session, room, published, pass } = control()
    session.sendAc('on')
    links[0]!.on.onState('reconnecting')
    expect(room().command).toMatchObject({ phase: 'unknown' })
    links[0]!.on.onState('connected')
    send('status', fx.online, true)
    pass(600_000)
    expect(published()).toHaveLength(1)
  })
  test.each(['logout', 'stop', 'refused login'])('%s ends a waiting command without a message', (how) => {
    const { session, answer } = control()
    session.sendAc('on')
    if (how === 'logout') session.logout()
    if (how === 'stop') session.stop()
    if (how === 'refused login') links[0]!.on.onState('refused')
    const after = session.getSnapshot()
    expect(JSON.stringify(after)).not.toContain('phase')
    answer({ ok: true })
    vi.advanceTimersByTime(ANSWER_MS)
    expect(session.getSnapshot()).toBe(after)
  })
  test('the next member does not see the command of the last one', () => {
    const { session, room, pass } = control()
    session.sendAc('on')
    pass(ANSWER_MS)
    session.logout()
    session.login(login, false)
    links[1]!.on.onState('connected')
    expect(room().command).toBeNull()
  })
  test('after a logout nothing can be sent', () => {
    const { session, published } = control()
    session.logout()
    session.sendAc('on')
    session.changeSetting({ field: 'quiet_mode', value: true })
    expect(published()).toEqual([])
  })
})

describe('settings', () => {
  beforeEach(() => void vi.useFakeTimers())
  afterEach(() => {
    expect(vi.getTimerCount()).toBe(0)
    vi.useRealTimers()
  })
  const inUse = (change: object, retained = false) => send('config/current', { ...fx.currentConfig, ...change }, retained)

  test('opening and reconnecting sends nothing', () => {
    const { published, pass } = control()
    links[0]!.on.onState('reconnecting')
    links[0]!.on.onState('connected')
    pass(60_000)
    expect(published()).toEqual([])
  })
  test('a change sends all three values, and is saved when the device uses them', () => {
    const { session, room, published } = control()
    inUse({ empty_timeout_s: 420 })
    session.changeSetting({ field: 'quiet_mode', value: true })
    expect(published()).toMatchObject([
      { kind: 'config', body: { v: 1, empty_off: true, empty_timeout_s: 420, quiet_mode: true } },
    ])
    expect(room().settings).toMatchObject({ phase: 'saving' })
    session.changeSetting({ field: 'empty_off', value: false })
    expect(published()).toHaveLength(1)
    inUse({ empty_timeout_s: 420, quiet_mode: true })
    expect(room().settings).toMatchObject({ phase: 'saved' })
  })
  test('refused by the device', () => {
    const { session, room } = control()
    session.changeSetting({ field: 'quiet_mode', value: true })
    send('event', { v: 1, ts: null, type: 'cmd_refused', detail: { reason: 'invalid', source: 'app' } })
    expect(room().settings).toMatchObject({ phase: 'refused' })
  })
  test('no answer in 10 s: unknown, and withdrawn', () => {
    const { session, room, published, pass } = control()
    session.changeSetting({ field: 'quiet_mode', value: true })
    pass(ANSWER_MS)
    expect(room().settings).toMatchObject({ phase: 'unknown' })
    expect(published()).toMatchObject([{ withdrawn: true }])
  })
  test('the connection closes: unknown', () => {
    const { session, room } = control()
    session.changeSetting({ field: 'quiet_mode', value: true })
    links[0]!.on.onState('reconnecting')
    expect(room().settings).toMatchObject({ phase: 'unknown' })
  })
  test('not possible: offline, disconnected, or before the settings are known', () => {
    const { session, room, published } = control()
    send('status', fx.offline)
    session.changeSetting({ field: 'quiet_mode', value: true })
    links[0]!.on.onState('reconnecting')
    session.changeSetting({ field: 'quiet_mode', value: true })
    expect(published()).toEqual([])
    expect(room().settings).toBeNull()
  })
  test('a time outside the limits blocks the switches, and a time that is not allowed is never sent', () => {
    const { session, published } = control()
    inUse({ empty_timeout_s: 120 })
    session.changeSetting({ field: 'quiet_mode', value: true })
    session.changeSetting({ field: 'empty_timeout_s', value: 60 })
    expect(published()).toEqual([])
    session.changeSetting({ field: 'empty_timeout_s', value: 300 })
    expect(published()).toMatchObject([{ body: { empty_timeout_s: 300 } }])
    inUse({ empty_timeout_s: 300 })
  })
  test('an AC command and a setting do not wait for each other', () => {
    const { session, published, answer } = control()
    session.sendAc('on')
    session.changeSetting({ field: 'quiet_mode', value: true })
    expect(published().map((message) => message.kind)).toEqual(['cmd', 'config'])
    session.stop()
    answer({ ok: true })
  })
})

describe('other tabs', () => {
  test('logging out tells them, without any detail', () => {
    const { session } = control()
    session.logout()
    expect(tabs.told).toBe(1)
  })
  test('hearing it logs out here too, also when only this tab has the login, and does not tell again', () => {
    const { session } = control()
    saveLogin(stores, login, false)
    tabs.hear!()
    expect(session.getSnapshot()).toEqual({ screen: 'login', busy: false, error: null })
    expect(loadLogin(stores)).toBeNull()
    expect(links[0]!.open).toBe(false)
    expect(tabs.told).toBe(0)
  })
  test('a login that is just being typed or checked is not disturbed', () => {
    const session = create()
    session.start()
    session.login(login, false)
    tabs.hear!()
    expect(session.getSnapshot()).toMatchObject({ busy: true })
    expect(links[0]!.open).toBe(true)
  })
  test('stop ends the listening', () => {
    const { session } = control()
    session.stop()
    expect(tabs.hear).toBeNull()
  })
})

test('the room has the email of the login for the settings page', () => {
  expect(control().room().email).toBe(login.email)
})
