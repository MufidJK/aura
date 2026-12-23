import { describe, expect, test } from 'vitest'
import * as fx from '../contract/fixtures.ts'
import type { DeviceMessage } from '../contract/messages.ts'
import { connectionLost, initialDeviceState, reduce, type DeviceState } from './reduce.ts'
import {
  followSettings,
  giveUpSettings,
  requestSettings,
  settingBlock,
  shownSettings,
  type SettingsChange,
} from './settings.ts'

const T0 = 1798790400_000
const msg = (kind: DeviceMessage['kind'], body: object) => ({ kind, body }) as DeviceMessage
const current = (change: object = {}) => msg('config/current', { ...fx.currentConfig, ...change })
const device = (...messages: DeviceMessage[]) =>
  messages.reduce<DeviceState>((state, message) => reduce(state, message, T0, true), initialDeviceState)
const ready = (change: object = {}) => device(msg('status', fx.online), current(change))

const saving: SettingsChange = {
  phase: 'saving',
  field: 'quiet_mode',
  requested: { empty_off: true, empty_timeout_s: 900, quiet_mode: true },
}

describe('which control may be used', () => {
  const blocks = (state: DeviceState, change: SettingsChange | null = null, connected = true) =>
    (['empty_off', 'empty_timeout_s', 'quiet_mode'] as const).map((field) => settingBlock(field, change, state, connected))

  test('connected, online, and the settings are known: all three', () => {
    expect(blocks(ready())).toEqual([null, null, null])
  })
  test('the same connection rules as for the AC', () => {
    expect(blocks(ready(), null, false)).toEqual(Array(3).fill('disconnected'))
    expect(blocks(device(msg('status', fx.offline), current()))).toEqual(Array(3).fill('offline'))
    expect(blocks(connectionLost(ready()))).toEqual(Array(3).fill('offline'))
    expect(blocks(device(msg('status', fx.online)))).toEqual(Array(3).fill('no_config'))
  })
  test('none while a change is waiting', () => {
    expect(blocks(ready(), saving)).toEqual(Array(3).fill('waiting'))
  })
  test('the time only counts while automatic off is on', () => {
    expect(blocks(ready({ empty_off: false }))).toEqual([null, 'automatic_off', null])
  })
  test.each([60, 120, 299, 7201])('%i s would make the device refuse every change: the time goes first', (empty_timeout_s) => {
    expect(blocks(ready({ empty_timeout_s }))).toEqual(['timeout_first', null, 'timeout_first'])
    expect(blocks(ready({ empty_timeout_s, empty_off: false }))).toEqual(['timeout_first', null, 'timeout_first'])
  })
})

test('a change has all three values, the other two from the newest settings', () => {
  const config = ready({ empty_timeout_s: 420, quiet_mode: true }).config!
  expect(requestSettings(config, { field: 'empty_off', value: false })).toEqual({
    phase: 'saving',
    field: 'empty_off',
    requested: { empty_off: false, empty_timeout_s: 420, quiet_mode: true },
  })
})

describe('the answer to a change', () => {
  const follow = (change: SettingsChange | null, message: DeviceMessage, retained = false) =>
    followSettings(change, message, retained, T0)

  test('confirmed only when all three values are in use', () => {
    expect(follow(saving, current())).toBe(saving)
    expect(follow(saving, current({ quiet_mode: true, empty_timeout_s: 300 }))).toBe(saving)
    expect(follow(saving, current({ quiet_mode: true }))).toEqual({ ...saving, phase: 'saved', at: T0 })
  })
  test('refused by an event about the app without an id', () => {
    const event = (detail: object) => msg('event', { v: 1, ts: null, type: 'cmd_refused', detail })
    expect(follow(saving, event({ reason: 'invalid', source: 'app', id: 'c-1' }))).toBe(saving)
    expect(follow(saving, event({ reason: 'boot_grace', source: 'automation' }))).toBe(saving)
    expect(follow(saving, event({ reason: 'invalid', source: 'app' }), true)).toBe(saving)
    expect(follow(saving, event({ reason: 'invalid', source: 'app' }))).toEqual({ ...saving, phase: 'refused' })
  })
  test('no answer: unknown, until the settings are in use after all', () => {
    const unknown = giveUpSettings(saving)
    expect(unknown).toEqual({ ...saving, phase: 'unknown' })
    expect(follow(unknown, current())).toBe(unknown)
    expect(follow(unknown, current({ quiet_mode: true }), true)).toMatchObject({ phase: 'saved' })
  })
  test('what has ended stays ended', () => {
    const saved: SettingsChange = { ...saving, phase: 'saved', at: T0 }
    expect(giveUpSettings(saved)).toBe(saved)
    expect(giveUpSettings(null)).toBeNull()
    expect(follow(null, current())).toBeNull()
  })
})

describe('what the controls show', () => {
  const config = ready().config!
  test('config/current, and only the changed control shows the new choice while it is waiting', () => {
    expect(shownSettings(null, config)).toMatchObject({ quiet_mode: false })
    expect(shownSettings(saving, config)).toMatchObject({ empty_off: true, empty_timeout_s: 900, quiet_mode: true })
    // Somebody changes the time on the device in the same moment.
    expect(shownSettings(saving, { ...config, empty_timeout_s: 300 })).toMatchObject({ empty_timeout_s: 300, quiet_mode: true })
  })
  test.each(['refused', 'unknown'] as const)('after "%s" they go back', (phase) => {
    expect(shownSettings({ ...saving, phase }, config)).toMatchObject({ quiet_mode: false })
  })
})
