import { describe, expect, test } from 'vitest'
import * as fx from '../contract/fixtures.ts'
import type { DeviceMessage } from '../contract/messages.ts'
import { connectionLost, countRejected, initialDeviceState, reduce, type DeviceState } from './reduce.ts'
import {
  acView,
  compressorWaitSeconds,
  deviceOnline,
  lastDataAt,
  presenceView,
  readings,
  telemetryFreshness,
} from './selectors.ts'

const TS = 1798790400
const T0 = TS * 1000
const msg = (kind: DeviceMessage['kind'], body: object) => ({ kind, body }) as DeviceMessage
const play = (steps: [DeviceMessage, number?, boolean?][], from: DeviceState = initialDeviceState) =>
  steps.reduce((s, [m, at = T0, retained = false]) => reduce(s, m, at, retained), from)

const telemetry = (change: object = {}) => msg('telemetry', { ...fx.telemetry, ...change })
const acState = (ac: object, change: object = {}) =>
  msg('state', { ...fx.state, ...change, ac: { ...fx.state.ac, ...ac } })

describe('online', () => {
  test('is unknown before the first status', () => {
    expect(deviceOnline(initialDeviceState)).toBeNull()
  })
  test('follows the last status', () => {
    const on = play([[msg('status', fx.online)]])
    expect(deviceOnline(on)).toBe(true)
    expect(deviceOnline(play([[msg('status', fx.offline)]], on))).toBe(false)
  })
  test('is unknown again when our own connection is lost', () => {
    expect(deviceOnline(connectionLost(play([[msg('status', fx.online)]])))).toBeNull()
  })
})

describe('online since', () => {
  const on = msg('status', fx.online)
  const off = msg('status', fx.offline)
  const since = (state: DeviceState) => state.onlineSince
  test('the first online status, and nothing while offline or unknown', () => {
    expect(since(initialDeviceState)).toBeNull()
    const online = play([[on, T0, true]])
    expect(since(online)).toBe(T0)
    expect(since(play([[off, T0 + 1000]], online))).toBeNull()
    expect(since(connectionLost(online))).toBeNull()
    expect(since(play([[on, T0 + 9000, true]], connectionLost(online)))).toBe(T0 + 9000)
  })
  test('a retained status again changes nothing, a live one means a restart', () => {
    expect(since(play([[on, T0, true], [on, T0 + 1000, true]]))).toBe(T0)
    expect(since(play([[on, T0, true], [on, T0 + 1000]]))).toBe(T0 + 1000)
  })
})

describe('radar', () => {
  test('the last setup, retained or not, stays when only our connection is lost', () => {
    expect(initialDeviceState.radarSetup).toBeNull()
    const known = play([[msg('radar/setup', fx.radarSetup), T0, true]])
    expect(known.radarSetup).toEqual(fx.radarSetup)
    expect(connectionLost(known).radarSetup).toEqual(fx.radarSetup)
    expect(play([[msg('radar/setup', fx.radarSetupUnknown)]], known).radarSetup).toEqual(fx.radarSetupUnknown)
  })
  test('the last AC sessions: null for older firmware, and kept when the connection is lost', () => {
    expect(initialDeviceState.cooling).toBeNull()
    const known = play([[msg('cooling', fx.cooling), T0, true]])
    expect(known.cooling).toEqual(fx.cooling)
    expect(connectionLost(known).cooling).toEqual(fx.cooling)
    expect(play([[msg('cooling', fx.coolingNew)]], known).cooling).toEqual(fx.coolingNew)
  })
  test('a live message is not part of the device state', () => {
    expect(play([[msg('radar/live', fx.radarLive)]])).toBe(initialDeviceState)
  })
})

describe('freshness', () => {
  const live = play([[msg('status', fx.online)], [telemetry()]])
  test('waiting, live for 90 s, then stale', () => {
    expect(telemetryFreshness(initialDeviceState, T0, true)).toBe('waiting')
    expect(telemetryFreshness(live, T0 + 90_000, true)).toBe('live')
    expect(telemetryFreshness(live, T0 + 90_001, true)).toBe('stale')
  })
  test('the arrival time decides, not ts', () => {
    const late = play([[telemetry({ ts: TS - 86_400 })]])
    expect(telemetryFreshness(late, T0 + 1000, true)).toBe('live')
  })
  test('stale at once when the device or the broker is gone', () => {
    const off = play([[msg('status', fx.offline)]], live)
    expect(telemetryFreshness(off, T0 + 1000, true)).toBe('stale')
    expect(telemetryFreshness(live, T0 + 1000, false)).toBe('stale')
  })
  test('a clock that was set back does not keep a value live', () => {
    expect(telemetryFreshness(live, T0 - 1000, true)).toBe('live')
    expect(telemetryFreshness(live, T0 - 3_600_000, true)).toBe('stale')
  })
  test('retained telemetry is ignored: its age is unknown', () => {
    expect(telemetryFreshness(play([[telemetry(), T0, true]]), T0, true)).toBe('waiting')
  })
})

describe('time of the last data', () => {
  test('is ts, or the arrival time when the device clock is not set', () => {
    expect(lastDataAt(play([[telemetry(), T0 + 5000]]))).toBe(T0)
    expect(lastDataAt(play([[telemetry({ ts: null }), T0 + 5000]]))).toBe(T0 + 5000)
    expect(lastDataAt(initialDeviceState)).toBeNull()
  })
})

describe('readings', () => {
  test('waiting before the first message', () => {
    expect(readings(initialDeviceState)).toEqual({
      temperature: { kind: 'waiting' },
      humidity: { kind: 'waiting' },
      light: { kind: 'waiting' },
      outlet: null,
    })
  })
  test('values', () => {
    expect(readings(play([[telemetry({ temp_c: 0, lux: 0 })]]))).toEqual({
      temperature: { kind: 'value', value: 0 },
      humidity: { kind: 'value', value: 78 },
      light: { kind: 'value', value: 0 },
      outlet: null,
    })
  })
  test('ok: false hides a number, and ok: true with null is an error too', () => {
    const r = readings(play([[telemetry({ temp_ok: false, lux: null, lux_ok: true })]]))
    expect(r.temperature).toEqual({ kind: 'error' })
    expect(r.humidity).toEqual({ kind: 'error' })
    expect(r.light).toEqual({ kind: 'error' })
  })
  test('the outlet probe appears once it has worked, and then its failure shows', () => {
    const seen = play([[telemetry({ outlet_temp_c: 14.5, outlet_ok: true })]])
    expect(readings(seen).outlet).toEqual({ kind: 'value', value: 14.5 })
    expect(readings(play([[telemetry()]], seen)).outlet).toEqual({ kind: 'error' })
  })
})

describe('presence', () => {
  const view = (change: object) => presenceView(play([[telemetry(change)]]), false)
  const radar = (r: object) => ({ radar: { target: 'none', moving_cm: null, still_cm: null, ok: true, ...r } })
  test('waiting', () => {
    expect(presenceView(initialDeviceState, false)).toEqual({ kind: 'waiting' })
  })
  test('a still person with a distance', () => {
    expect(view({})).toEqual({ kind: 'occupied', movement: 'still', distanceCm: 180, radarOk: true })
  })
  test('both targets: the movement and its distance win', () => {
    expect(view(radar({ target: 'both', moving_cm: 75, still_cm: 120 }))).toMatchObject({
      movement: 'moving',
      distanceCm: 75,
    })
  })
  test('occupied without a target has no movement and no distance', () => {
    expect(view(radar({}))).toMatchObject({ movement: null, distanceCm: null })
  })
  test('a failed radar never gives a distance', () => {
    expect(view(radar({ target: 'still', still_cm: 180, ok: false }))).toEqual({
      kind: 'occupied',
      movement: null,
      distanceCm: null,
      radarOk: false,
    })
  })
  test.each(['leaving', 'empty', 'unknown'])('a failed radar cannot say that nobody is there: %s', (presence) => {
    expect(view({ presence, ...radar({ target: null, ok: false }) })).toEqual({ kind: 'unknown', radarOk: false })
  })
  test('without the device or our connection nobody knows, and there is no distance', () => {
    const live = play([[msg('status', fx.online)], [telemetry()]])
    const unknown = { kind: 'unknown', radarOk: true }
    expect(presenceView(live, false)).toMatchObject({ kind: 'occupied' })
    expect(presenceView(connectionLost(live), true)).toEqual(unknown)
    expect(presenceView(play([[msg('status', fx.offline)]], live), false)).toEqual(unknown)
    expect(presenceView(initialDeviceState, true)).toEqual(unknown)
  })
  test('leaving is not empty', () => {
    expect(view({ presence: 'leaving' })).toEqual({ kind: 'leaving', radarOk: true })
    expect(view({ presence: 'empty' })).toEqual({ kind: 'empty', radarOk: true })
    expect(view({ presence: 'unknown' })).toEqual({ kind: 'unknown', radarOk: true })
  })
})

describe('AC', () => {
  const T1 = T0 + 60_000
  const off = acState({ power: 'off', source: 'remote' }, { ts: TS + 60 })

  test('waiting before the first state', () => {
    expect(acView(initialDeviceState)).toEqual({ kind: 'waiting' })
  })
  test('the first state only says that the change was not later', () => {
    expect(acView(play([[acState({}), T1, true]]))).toEqual({
      kind: 'known',
      power: 'on',
      source: 'button',
      confirmed: false,
      changed: { at: T0, exact: false },
    })
  })
  test('a change that we saw has an exact time, and a repeated state does not move it', () => {
    const changed = play([[acState({}), T0, true], [off, T1]])
    expect(acView(changed)).toMatchObject({ power: 'off', source: 'remote', changed: { at: T1, exact: true } })
    const repeated = play([[acState({ power: 'off', source: 'remote' }, { ts: TS + 65 }), T1 + 5000]], changed)
    expect(acView(repeated)).toMatchObject({ changed: { at: T1, exact: true } })
  })
  test('a change while the device or we were away is not exact', () => {
    const before = play([[acState({}), T0, true]])
    const deviceBack = play([[msg('status', fx.offline)], [msg('status', fx.online)], [off, T1]], before)
    expect(acView(deviceBack)).toMatchObject({ changed: { exact: false } })
    expect(acView(play([[off, T1, true]], connectionLost(before)))).toMatchObject({ changed: { exact: false } })
  })
  test('a retained status that arrives after the retained state does not spoil the next change', () => {
    const s = play([[acState({}), T0, true], [msg('status', fx.online), T0, true], [off, T1]])
    expect(acView(s)).toMatchObject({ changed: { at: T1, exact: true } })
  })
  test('without a device clock, only a live state has a time', () => {
    expect(acView(play([[acState({}, { ts: null }), T1, true]]))).toMatchObject({ changed: null })
    expect(acView(play([[acState({}, { ts: null }), T1]]))).toMatchObject({ changed: { at: T1, exact: false } })
  })
})

describe('compressor countdown', () => {
  const wait = (retained: boolean, ts: number | null, at = T0) =>
    play([[acState({ power: 'off' }, { compressor_wait_s: 180, ts }), at, retained]])
  test('counts down from the arrival', () => {
    expect(compressorWaitSeconds(wait(false, TS), T0)).toBe(180)
    expect(compressorWaitSeconds(wait(false, TS), T0 + 45_500)).toBe(135)
    expect(compressorWaitSeconds(wait(false, TS), T0 + 999_000)).toBe(0)
  })
  test('a live state does not trust a device clock that runs behind', () => {
    expect(compressorWaitSeconds(wait(false, TS - 100), T0)).toBe(180)
  })
  test('a retained state is as old as its ts', () => {
    expect(compressorWaitSeconds(wait(true, TS, T0 + 100_000), T0 + 100_000)).toBe(80)
  })
  test('a retained state from the future or without ts counts from the arrival', () => {
    expect(compressorWaitSeconds(wait(true, TS + 500), T0 + 10_000)).toBe(170)
    expect(compressorWaitSeconds(wait(true, null), T0 + 10_000)).toBe(170)
  })
  test('is never more than the device said, and 0 without a state', () => {
    expect(compressorWaitSeconds(wait(false, TS), T0 - 5000)).toBe(180)
    expect(compressorWaitSeconds(initialDeviceState, T0)).toBe(0)
  })
})

describe('events', () => {
  const event = (n: number) => msg('event', { v: 1, ts: TS + n, type: 'boot', detail: {} })
  test('newest first, at most 50, each with its own key', () => {
    const s = play(Array.from({ length: 60 }, (_, n) => [event(n), T0 + n * 1000]))
    expect(s.events).toHaveLength(50)
    expect(s.events[0]?.at).toBe(T0 + 59_000)
    expect(s.events[49]?.at).toBe(T0 + 10_000)
    expect(new Set(s.events.map((e) => e.key)).size).toBe(50)
  })
  test('uses the arrival time without ts', () => {
    const s = play([[msg('event', { v: 1, ts: null, type: 'boot', detail: {} }), T0 + 7000]])
    expect(s.events[0]?.at).toBe(T0 + 7000)
  })
  test('a retained event is ignored: it is not from now', () => {
    expect(play([[event(0), T0, true]]).events).toEqual([])
  })
  test('stay when the connection is lost', () => {
    expect(connectionLost(play([[event(0)]])).events).toHaveLength(1)
  })
})

describe('AC changes without an event of their own', () => {
  const T1 = T0 + 60_000
  const before = play([[msg('status', fx.online), T0, true], [acState({ power: 'off', source: 'remote' }), T0, true]])
  const on = (source: string, change: object = {}) => acState({ power: 'on', source }, { ts: TS + 60, ...change })

  test.each(['app', 'button', 'local'])('changed by "%s": one line, with the time of the device', (source) => {
    expect(play([[on(source), T1 + 400]], before).events).toEqual([
      { key: 0, at: T1, type: 'ac_changed', detail: { power: 'on', source } },
    ])
  })
  test.each(['automation', 'remote', 'schedule', null])('changed by "%s": no line, or there would be two', (source) => {
    expect(play([[acState({ power: 'on', source }, { ts: TS + 60 }), T1]], before).events).toEqual([])
  })
  test('the same state again, or only another source, is no change', () => {
    const changed = play([[on('app'), T1], [on('app', { ts: TS + 65 }), T1 + 5000], [on('button', { ts: TS + 70 }), T1 + 9000]], before)
    expect(changed.events).toHaveLength(1)
  })
  test('no line when the change can have been missed', () => {
    expect(play([[on('app'), T0, true]], before).events).toEqual([])
    expect(play([[on('app')]]).events).toEqual([])
    expect(play([[on('app'), T1]], connectionLost(before)).events).toEqual([])
    expect(play([[msg('status', fx.offline)], [msg('status', fx.online)], [on('app'), T1]], before).events).toEqual([])
  })
  test('no line when the AC became unknown', () => {
    expect(play([[acState({ power: 'unknown', source: 'app' }), T1]], before).events).toEqual([])
  })
})

test('the firmware version is the last one seen, also when the device is gone', () => {
  expect(initialDeviceState.firmware).toBeNull()
  const gone = play([[msg('status', fx.online)], [msg('status', fx.offline)]])
  expect(gone.firmware).toBe('0.1.0')
  expect(connectionLost(gone).firmware).toBe('0.1.0')
})

test('config/current is kept, cmd/result changes nothing here: control.ts follows it', () => {
  expect(play([[msg('config/current', fx.currentConfig)]]).config).toEqual(fx.currentConfig)
  expect(play([[msg('cmd/result', fx.okResult)]])).toBe(initialDeviceState)
})

test('rejected messages are counted', () => {
  expect(countRejected(countRejected(initialDeviceState)).rejected).toBe(2)
})
