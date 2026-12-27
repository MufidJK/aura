import { afterEach, beforeEach, describe, expect, test, vi } from 'vitest'
import type { BrokerUrl } from '../connection/broker-url.ts'
import type { TransportListeners, TransportOptions } from '../connection/transport.ts'
import * as fx from '../contract/fixtures.ts'
import { ANSWER_MS } from '../device/control.ts'
import { WINDOW_MS, type RadarFrame } from '../radar/types.ts'
import { proofOf } from '../update/proof.ts'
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
let tab: { visible: boolean; hear: (() => void) | null }
let stores: LoginStores
let now: number
beforeEach(() => {
  links = []
  const [inTab, onDevice] = [memoryStore(), memoryStore()]
  stores = { tab: () => inTab, device: () => onDevice }
  now = 1000
  tabs = { told: 0, hear: null }
  tab = { visible: true, hear: null }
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
    visibility: {
      isVisible: () => tab.visible,
      onChange: (listener) => {
        tab.hear = listener
        return () => void (tab.hear = null)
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

/** The room of `control`, with firmware that knows live radar data. */
function radarRoom() {
  const all = control()
  send('radar/setup', fx.radarSetup, true)
  const requests = () => links.flatMap((link) => link.published).filter(({ body }) => body.type === 'radar_live')
  const answerRadar = (body: object = { ok: true }) =>
    send('cmd/result', { v: 1, id: requests().at(-1)!.body.id, ...body })
  const show = (visible: boolean) => {
    tab.visible = visible
    tab.hear?.()
  }
  const live = (change: object = {}, retained = false) => send('radar/live', { ...fx.radarLive, ...change }, retained)
  /** Every second, so that `now` is right when a timer fires. */
  const seconds = (count: number) => {
    for (let i = 0; i < count; i++) all.pass(1000)
  }
  return { ...all, requests, answerRadar, show, live, seconds }
}

describe('asking for live radar data', () => {
  let leave = () => {}
  beforeEach(() => void vi.useFakeTimers())
  afterEach(() => {
    leave()
    leave = () => {}
    expect(vi.getTimerCount()).toBe(0)
    vi.useRealTimers()
  })
  const enter = (session: ReturnType<typeof create>, onFrame: (frame: RadarFrame) => void = () => {}) => {
    leave = session.radar.start(onFrame)
  }

  test('nothing before the page is open, then at once and every 30 s, and nothing after it', () => {
    const { session, published, requests, answerRadar, seconds } = radarRoom()
    seconds(60)
    expect(published()).toEqual([])
    enter(session)
    expect(published()).toEqual([
      { kind: 'cmd', body: { v: 1, id: expect.stringMatching(/^c-[0-9a-f]{16}$/), type: 'radar_live' }, withdrawn: false },
    ])
    answerRadar()
    seconds(29)
    expect(requests()).toHaveLength(1)
    seconds(1)
    expect(requests()).toHaveLength(2)
    leave()
    leave()
    expect(vi.getTimerCount()).toBe(0)
    seconds(120)
    expect(requests()).toHaveLength(2)
  })
  test('one hour of an open page is 120 requests and the one at the start', () => {
    const { session, published, answerRadar, seconds } = radarRoom()
    enter(session)
    for (let half = 0; half < 120; half++) {
      answerRadar()
      seconds(30)
    }
    expect(published()).toHaveLength(121)
  })
  test('leaving twice does not end a new visit', () => {
    const { session, requests, seconds } = radarRoom()
    const first = session.radar.start(() => {})
    first()
    enter(session)
    first()
    seconds(5)
    expect(requests()).toHaveLength(2)
  })
  test('a hidden tab asks for nothing, and a visible one at once', () => {
    const { session, requests, show, seconds } = radarRoom()
    show(false)
    enter(session)
    seconds(60)
    expect(requests()).toHaveLength(0)
    show(true)
    expect(requests()).toHaveLength(1)
    show(false)
    seconds(60)
    show(true)
    expect(requests()).toHaveLength(2)
  })
  test('the tab is watched only while the page is open', () => {
    const { session } = radarRoom()
    expect(tab.hear).toBeNull()
    enter(session)
    expect(tab.hear).not.toBeNull()
    leave()
    expect(tab.hear).toBeNull()
  })
  test('never more than one request in 5 s, however often the page is opened', () => {
    const { session, requests, seconds } = radarRoom()
    enter(session)
    seconds(1)
    leave()
    seconds(1)
    enter(session)
    seconds(2)
    expect(requests()).toHaveLength(1)
    seconds(1)
    expect(requests()).toHaveLength(2)
  })
  test('older firmware sends no radar/setup, and is never asked', () => {
    const { session, published, pass } = control()
    enter(session)
    pass(60_000)
    expect(published()).toEqual([])
    send('radar/setup', fx.radarSetupUnknown)
    expect(published()).toHaveLength(1)
  })
  test('after a reconnect it asks as soon as the device is known to be online', () => {
    const { session, requests, seconds } = radarRoom()
    enter(session)
    seconds(8)
    links[0]!.on.onState('reconnecting')
    expect(requests()).toMatchObject([{ withdrawn: true }])
    seconds(60)
    links[0]!.on.onState('connected')
    expect(requests()).toHaveLength(1)
    send('status', fx.online, true)
    expect(requests()).toHaveLength(2)
  })
  test('nothing while the device is offline, and at once when it is back', () => {
    const { session, requests, answerRadar, seconds } = radarRoom()
    enter(session)
    answerRadar()
    seconds(8)
    send('status', fx.offline)
    seconds(60)
    expect(requests()).toHaveLength(1)
    send('status', fx.online)
    expect(requests()).toHaveLength(2)
    answerRadar()
    seconds(29)
    expect(requests()).toHaveLength(2)
  })
  test('a device that restarted without "offline" has lost its live session: asked again', () => {
    const { session, requests, answerRadar, seconds } = radarRoom()
    enter(session)
    answerRadar()
    seconds(8)
    send('status', fx.online, true)
    expect(requests()).toHaveLength(1)
    send('status', fx.online)
    expect(requests()).toHaveLength(2)
    seconds(1)
    send('status', fx.online)
    seconds(3)
    expect(requests()).toHaveLength(2)
    seconds(1)
    expect(requests()).toHaveLength(3)
  })
  test('no answer in 10 s: withdrawn, never sent again, and nothing of it on the screen', () => {
    const { session, room, requests, seconds } = radarRoom()
    enter(session)
    const before = room()
    seconds(9)
    expect(requests()).toMatchObject([{ withdrawn: false }])
    seconds(1)
    expect(requests()).toMatchObject([{ withdrawn: true }])
    seconds(20)
    expect(new Set(requests().map(({ body }) => body.id)).size).toBe(2)
    expect(room()).toBe(before)
  })
  test('nothing could be sent: again after 5 s', () => {
    const { session, requests, seconds } = radarRoom()
    links[0]!.writable = false
    enter(session)
    seconds(4)
    links[0]!.writable = true
    expect(requests()).toHaveLength(0)
    seconds(1)
    expect(requests()).toHaveLength(1)
  })
  test('refused: no more requests, until the page is opened again', () => {
    const { session, room, requests, answerRadar, seconds } = radarRoom()
    expect(room().radarRefused).toBe(false)
    enter(session)
    answerRadar({ ok: false, reason: 'unsupported' })
    expect(room()).toMatchObject({ radarRefused: true, command: null, settings: null })
    seconds(60)
    send('status', fx.online)
    seconds(60)
    expect(requests()).toHaveLength(1)
    leave()
    expect(room().radarRefused).toBe(true)
    enter(session)
    expect(room().radarRefused).toBe(false)
    expect(requests()).toHaveLength(2)
  })
  test('a refusal after more than 10 s is still a refusal', () => {
    const { session, room, requests, answerRadar, seconds } = radarRoom()
    enter(session)
    seconds(12)
    answerRadar({ ok: false })
    expect(room().radarRefused).toBe(true)
    seconds(60)
    expect(requests()).toHaveLength(1)
  })
  test.each(['logout', 'stop', 'refused login'])('%s ends it, also while the page is still open', (how) => {
    const { session, requests, seconds } = radarRoom()
    enter(session)
    if (how === 'logout') session.logout()
    if (how === 'stop') session.stop()
    if (how === 'refused login') links[0]!.on.onState('refused')
    expect(vi.getTimerCount()).toBe(0)
    seconds(60)
    expect(requests()).toHaveLength(1)
  })

  describe('next to an AC command or a setting', () => {
    const steps = ['radar', 'ac', 'state'] as const
    const orders = steps.flatMap((a) =>
      steps.filter((b) => b !== a).map((b) => [a, b, steps.find((c) => c !== a && c !== b)!] as const),
    )
    test.each(orders)('answers in the order %s, %s, %s', (...order) => {
      const { session, room, published, acIs } = radarRoom()
      session.sendAc('on')
      const ac = published().at(-1)!.body.id
      enter(session)
      const radar = published().at(-1)!.body.id
      expect(room().command).toMatchObject({ phase: 'sending', id: ac })
      for (const step of order) {
        const before = room()
        if (step === 'ac') send('cmd/result', { v: 1, id: ac, ok: true })
        if (step === 'state') acIs('on')
        if (step === 'radar') {
          send('cmd/result', { v: 1, id: radar, ok: true })
          expect(room()).toBe(before)
        }
      }
      expect(room().command).toMatchObject({ phase: 'accepted', id: ac })
    })
    test('a refused radar request leaves the AC command waiting, with its own 10 s', () => {
      const { session, room, published, answerRadar, seconds } = radarRoom()
      session.sendAc('on')
      seconds(4)
      enter(session)
      answerRadar({ ok: false, reason: 'unsupported' })
      expect(room().command).toMatchObject({ phase: 'sending' })
      seconds(5)
      expect(room().command).toMatchObject({ phase: 'sending' })
      seconds(1)
      expect(room().command).toMatchObject({ phase: 'unknown' })
      expect(published()).toMatchObject([{ withdrawn: true }, { withdrawn: false }])
    })
    test('an answered AC command leaves the radar request waiting, with its own 10 s', () => {
      const { session, room, published, requests, acIs, seconds } = radarRoom()
      enter(session)
      seconds(4)
      session.sendAc('on')
      send('cmd/result', { v: 1, id: published().at(-1)!.body.id, ok: true })
      acIs('on')
      expect(room().command).toMatchObject({ phase: 'accepted' })
      seconds(5)
      expect(requests()).toMatchObject([{ withdrawn: false }])
      seconds(1)
      expect(requests()).toMatchObject([{ withdrawn: true }])
      expect(room().command).toMatchObject({ phase: 'accepted' })
    })
    test('a radar request that waits does not block the AC button', () => {
      const { session, room, published, answer } = radarRoom()
      enter(session)
      expect(room().command).toBeNull()
      session.sendAc('on')
      expect(published().map(({ body }) => body.type)).toEqual(['radar_live', 'ac_set'])
      answer({ ok: false })
    })
    test('a refused radar request does not refuse a setting that is being saved', () => {
      const { session, room, requests, answerRadar } = radarRoom()
      session.changeSetting({ field: 'quiet_mode', value: true })
      enter(session)
      const { id } = requests()[0]!.body
      send('event', { v: 1, ts: null, type: 'cmd_refused', detail: { reason: 'unsupported', source: 'app', id } })
      answerRadar({ ok: false, reason: 'unsupported' })
      expect(room().settings).toMatchObject({ phase: 'saving' })
      send('config/current', { ...fx.currentConfig, quiet_mode: true })
      expect(room().settings).toMatchObject({ phase: 'saved' })
    })
  })
})

describe('live radar data', () => {
  const T0 = 1000
  const secondsOf = (frames: readonly RadarFrame[]) => frames.map(({ at }) => (at - T0) / 1000)

  test('60 messages reach the page, and the rest of the app hears nothing', () => {
    const { session, live } = radarRoom()
    const heard = vi.fn()
    session.subscribe(heard)
    const frames: RadarFrame[] = []
    const stop = session.radar.start((frame) => frames.push(frame))
    const before = session.getSnapshot()
    for (let second = 1; second <= 60; second++) {
      now = T0 + second * 1000
      live({ still_cm: 100 + second })
    }
    expect(frames.map(({ distanceCm }) => distanceCm)).toEqual(Array.from({ length: 60 }, (_, i) => 101 + i))
    expect(frames[0]).toMatchObject({ at: T0 + 1000, ok: true, still: true })
    expect(session.getSnapshot()).toBe(before)
    expect(heard).not.toHaveBeenCalled()
    stop()
    live()
    expect(frames).toHaveLength(60)
  })
  test('the answer "ok" to a request is not heard either', () => {
    const { session, answerRadar } = radarRoom()
    const stop = session.radar.start(() => {})
    const heard = vi.fn()
    session.subscribe(heard)
    const before = session.getSnapshot()
    answerRadar()
    expect(session.getSnapshot()).toBe(before)
    expect(heard).not.toHaveBeenCalled()
    stop()
  })
  test('a retained one is ignored, a broken one is counted', () => {
    const { session, room, live } = radarRoom()
    const onFrame = vi.fn()
    const stop = session.radar.start(onFrame)
    live({}, true)
    live({ move_energy: [1, 2] })
    expect(onFrame).not.toHaveBeenCalled()
    expect(session.radar.past(now)).toEqual([])
    expect(room().device.rejected).toBe(1)
    stop()
  })
  test('the past has what came while no page was open, for 2 minutes', () => {
    const { session, live } = radarRoom()
    for (let second = 0; second <= 200; second++) {
      now = T0 + second * 1000
      live()
    }
    const past = session.radar.past(now)
    expect(past).toHaveLength(WINDOW_MS / 1000 + 1)
    expect(past[0]?.at).toBe(T0 + 80_000)
    expect(session.radar.past(now + 119_000)).toHaveLength(2)
    expect(session.radar.past(now + 121_000)).toEqual([])
  })
  test('stays when only the connection is lost', () => {
    const { session, live } = radarRoom()
    live()
    links[0]!.on.onState('reconnecting')
    expect(session.radar.past(now)).toHaveLength(1)
  })
  test('a clock that is set back drops the old frames, a small step does not', () => {
    const { session, live } = radarRoom()
    now = T0 + 3_600_000
    live()
    now -= 1000
    live()
    expect(secondsOf(session.radar.past(now))).toEqual([3600, 3600.001])
    now = T0
    expect(session.radar.past(now)).toEqual([])
    live()
    expect(secondsOf(session.radar.past(now))).toEqual([0])
  })
  test.each(['logout', 'stop', 'refused login'])('is gone after: %s', (how) => {
    const { session, live } = radarRoom()
    live()
    if (how === 'logout') session.logout()
    if (how === 'stop') session.stop()
    if (how === 'refused login') links[0]!.on.onState('refused')
    expect(session.radar.past(now)).toEqual([])
    expect(session.radar.limits).toBeNull()
    live()
    expect(session.radar.past(now)).toEqual([])
  })
  test('the limits follow the setup, and are the same object until it changes', () => {
    const { session } = radarRoom()
    const { radar } = session
    const { limits } = radar
    expect(limits).toEqual({ move: fx.radarSetup.move_limits, still: fx.radarSetup.still_limits })
    send('telemetry', fx.telemetry)
    expect(session.radar).toBe(radar)
    expect(radar.limits).toBe(limits)
    send('radar/setup', { ...fx.radarSetup, max_move_zone: 0 })
    expect(radar.limits?.move).toEqual([50, 0, 0, 0, 0, 0, 0, 0, 0])
    send('radar/setup', fx.radarSetupUnknown)
    expect(radar.limits).toBeNull()
  })
})

describe('an update of the firmware', () => {
  beforeEach(() => void vi.useFakeTimers())
  afterEach(() => {
    expect(vi.getTimerCount()).toBe(0)
    vi.useRealTimers()
  })
  const PASSWORD = 'example-only-update'
  const ready = () => {
    const room = control()
    send('update', fx.updateIdle, true)
    return room
  }

  test('sends the version and a proof, and never the password', async () => {
    const { session, room, published, answer } = ready()
    await session.startUpdate('0.3.0', PASSWORD)
    expect(room().updateRequest).toMatchObject({ phase: 'sending', version: '0.3.0' })
    const [message] = published()
    expect(message).toMatchObject({ kind: 'cmd', body: { v: 1, type: 'ota_start', version: '0.3.0' } })
    expect(message!.body.proof).toBe(await proofOf(PASSWORD, 'aura-01', '0.3.0', message!.body.id as string))
    expect(JSON.stringify([message, room()])).not.toContain(PASSWORD)

    answer({ ok: true })
    expect(room().updateRequest).toMatchObject({ phase: 'accepted' })
    send('update', fx.updateDownloading)
    expect(room()).toMatchObject({ updateRequest: null, command: null, settings: null })
  })
  test('one press is one message, also while the proof is calculated', async () => {
    const { session, published, answer } = ready()
    await Promise.all([session.startUpdate('0.3.0', PASSWORD), session.startUpdate('0.3.0', PASSWORD)])
    expect(published()).toHaveLength(1)
    answer({ ok: false, reason: 'wrong_password' })
  })
  test('refused, and the next try is possible', async () => {
    const { session, room, published, answer } = ready()
    await session.startUpdate('0.3.0', 'wrong')
    answer({ ok: false, reason: 'wrong_password' })
    expect(room().updateRequest).toMatchObject({ phase: 'refused', reason: 'wrong_password' })
    await session.startUpdate('0.3.0', PASSWORD)
    expect(published()).toHaveLength(2)
    answer({ ok: false, reason: 'update_locked', retry_after_s: 900 })
    await session.startUpdate('0.3.0', PASSWORD)
    expect(published()).toHaveLength(2)
  })
  test('no answer in 10 s: unknown, and withdrawn', async () => {
    const { session, room, published, pass } = ready()
    await session.startUpdate('0.3.0', PASSWORD)
    pass(ANSWER_MS)
    expect(room().updateRequest).toMatchObject({ phase: 'unknown' })
    expect(published()).toMatchObject([{ withdrawn: true }])
  })
  test('a yes, and then nothing: unknown too', async () => {
    const { session, room, answer, pass } = ready()
    await session.startUpdate('0.3.0', PASSWORD)
    answer({ ok: true })
    pass(ANSWER_MS)
    expect(room().updateRequest).toMatchObject({ phase: 'unknown' })
  })
  test('the connection closes: unknown', async () => {
    const { session, room } = ready()
    await session.startUpdate('0.3.0', PASSWORD)
    links[0]!.on.onState('reconnecting')
    expect(room().updateRequest).toMatchObject({ phase: 'unknown' })
  })
  test('nothing could be sent', async () => {
    const { session, room } = ready()
    links[0]!.writable = false
    await session.startUpdate('0.3.0', PASSWORD)
    expect(room().updateRequest).toEqual({ phase: 'not_sent', version: '0.3.0' })
  })
  test('gone while the proof is calculated: nothing is sent', async () => {
    const { session, published } = ready()
    const start = session.startUpdate('0.3.0', PASSWORD)
    session.logout()
    await start
    expect(published()).toEqual([])
  })
  test('firmware that cannot update itself, or an AC that is on: nothing is sent', async () => {
    const { session, published, acIs } = control()
    await session.startUpdate('0.3.0', PASSWORD)
    send('update', fx.updateIdle, true)
    acIs('on')
    await session.startUpdate('0.3.0', PASSWORD)
    expect(published()).toEqual([])
  })
})
