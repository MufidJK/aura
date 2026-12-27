import { describe, expect, test } from 'vitest'
import * as fx from '../contract/fixtures.ts'
import type { DeviceMessage } from '../contract/messages.ts'
import { initialDeviceState, reduce, type DeviceState } from '../device/reduce.ts'
import { coolingView } from './view.ts'

const T0 = 1798790400_000
const TS = T0 / 1000
/** Every session of this room: 0.3 degrees less every 5 minutes, so 1.8 less in 30 minutes. */
const session = Array.from({ length: 19 }, (_, i) => Math.round((31.6 - 0.3 * i) * 10) / 10)
/** The same, stopped after 35 minutes: from minute 20 it does not reach 30 minutes further. */
const short = session.slice(0, 8)

interface Situation {
  /** Minutes since the AC turned on; null: the device does not know. */
  minutes?: number | null
  sessions?: (number | null)[][]
  power?: string
  telemetry?: object
  online?: boolean
}

function device({ minutes = 20, sessions = [session, session, session], power = 'on', telemetry = {}, online = true }: Situation = {}) {
  const on_ts = minutes === null ? null : TS - minutes * 60
  const messages = [
    { kind: 'state', body: { ...fx.state, ac: { ...fx.state.ac, power } } },
    { kind: 'telemetry', body: { ...fx.telemetry, ts: TS, temp_c: 30, ...telemetry } },
    { kind: 'cooling', body: { v: 1, on_ts, step_min: 5, sessions } },
    { kind: 'status', body: online ? fx.online : fx.offline },
  ] as DeviceMessage[]
  return messages.reduce<DeviceState>((state, message) => reduce(state, message, T0, false), initialDeviceState)
}
const view = (situation?: Situation) => coolingView(device(situation), T0, true)

describe('the forecast', () => {
  test('30 minutes ahead, from the last 3 sessions of the room, with a range', () => {
    const forecast = view()
    expect(forecast).toMatchObject({ kind: 'forecast' })
    if (forecast?.kind !== 'forecast') return
    expect(forecast.temperatureC).toBeCloseTo(28.2)
    expect(forecast.lowC).toBeCloseTo(28.2 - 0.5667)
    expect(forecast.highC).toBeCloseTo(28.2 + 0.5667)
  })
  test('from 10 to 60 minutes after ON', () => {
    const kinds = [0, 9.9, 10, 60, 60.1].map((minutes) => view({ minutes })?.kind ?? null)
    expect(kinds).toEqual(['early', 'early', 'forecast', 'forecast', null])
  })
  test('the clock of the phone does not matter', () => {
    const later = T0 + 7 * 60 * 60_000
    const state = device()
    const received = { ...state, telemetry: { ...state.telemetry!, receivedAt: later } }
    expect(coolingView(received, later, true)).toEqual(view())
  })
  test('a missing temperature inside a session is filled from its neighbours', () => {
    const gap = session.map((value, i) => (i === 4 || i === 5 ? null : value))
    expect(view({ sessions: [gap, gap, gap] })).toMatchObject({ kind: 'forecast' })
  })
  test('one session of the room that reaches 30 minutes further is enough', () => {
    const forecast = view({ sessions: [session, short, short] })
    expect(forecast).toMatchObject({ kind: 'forecast' })
    if (forecast?.kind !== 'forecast') return
    expect(forecast.temperatureC).toBeCloseTo(28.2)
  })
  test('a missing temperature at the needed minute is filled from its neighbours', () => {
    // Minute 20 + 30 is the 11th reading.
    const gap = session.map((value, i) => (i === 10 ? null : value))
    const forecast = view({ sessions: [short, short, gap] })
    expect(forecast).toMatchObject({ kind: 'forecast' })
    if (forecast?.kind !== 'forecast') return
    expect(forecast.temperatureC).toBeCloseTo(28.2)
  })
})

describe('no number', () => {
  test('in the first 3 sessions of a room: it says how far it is', () => {
    expect(view({ sessions: [] })).toEqual({ kind: 'learning', sessions: 0 })
    expect(view({ sessions: [session, session], minutes: 5 })).toEqual({ kind: 'learning', sessions: 2 })
    expect(view({ sessions: [session], minutes: null })).toEqual({ kind: 'learning', sessions: 1 })
  })
  test.each<[string, Situation]>([
    ['the AC is off', { power: 'off' }],
    ['the AC state is unknown', { power: 'unknown' }],
    ['nobody knows when it turned on', { minutes: null }],
    ['it turned on in the future', { minutes: -1 }],
    ['the temperature sensor is in error', { telemetry: { temp_c: null, temp_ok: false } }],
    ['the device has no clock', { telemetry: { ts: null } }],
    ['the device is offline', { online: false }],
    ['no session of the room reaches 30 minutes further', { sessions: [short, short, short] }],
    ['the first 10 minutes, but no session reaches from minute 10 to 40', { minutes: 5, sessions: [short, short, short] }],
    ['the first 10 minutes, with the temperature sensor in error', { minutes: 5, telemetry: { temp_c: null, temp_ok: false } }],
  ])('%s: nothing at all', (_, situation) => {
    expect(view(situation)).toBeNull()
  })
  test('old data, no connection, or older firmware: nothing at all', () => {
    expect(coolingView(device(), T0 + 91_000, true)).toBeNull()
    expect(coolingView(device(), T0, false)).toBeNull()
    expect(coolingView({ ...device(), cooling: null }, T0, true)).toBeNull()
  })
})
