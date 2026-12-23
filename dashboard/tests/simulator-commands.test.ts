import { beforeEach, describe, expect, test } from 'vitest'
import { buildAcSet, buildConfig } from '../src/contract/outgoing.ts'
import { createMessageParser } from '../src/contract/parse.ts'
import { DeviceSimulator, type Outgoing } from '../tools/device-simulator.ts'

const START = 1798790400_000
/** After the compressor rest that follows the start. */
const READY = START + 180_000
const parse = createMessageParser('aura-01')
let device: DeviceSimulator
beforeEach(() => {
  device = new DeviceSimulator('aura-01', () => 0.5)
  device.connect(START)
})

const encode = (payload: string | object) =>
  new TextEncoder().encode(typeof payload === 'string' ? payload : JSON.stringify(payload))
const cmd = (payload: string | object, now = READY, retained = false) =>
  device.receive('cmd', encode(payload), retained, now)
const config = (payload: string | object, now = READY, retained = false) =>
  device.receive('config', encode(payload), retained, now)
const kinds = (messages: Outgoing[]) => messages.map((message) => message.topic.replace('aura/aura-01/', ''))
const bodies = (messages: Outgoing[]) => messages.map((message) => message.body as Record<string, any>)
const fits = (messages: Outgoing[]) => {
  for (const { topic, body } of messages) expect(parse(topic, JSON.stringify(body))).toMatchObject({ ok: true })
}

describe('ac_set', () => {
  test('accepted: the result first, then the state', () => {
    const answer = cmd(buildAcSet('c-1', 'on'))
    fits(answer)
    expect(kinds(answer)).toEqual(['cmd/result', 'state'])
    expect(bodies(answer)[0]).toEqual({ v: 1, id: 'c-1', ok: true })
    expect(bodies(answer)[1]).toMatchObject({ ac: { power: 'on', source: 'app' }, compressor_wait_s: 0 })
  })
  test('ON is refused for 3 minutes after the start, with the time left and an event', () => {
    const answer = cmd(buildAcSet('c-1', 'on'), START + 45_500)
    fits(answer)
    expect(kinds(answer)).toEqual(['cmd/result', 'event'])
    expect(bodies(answer)[0]).toEqual({ v: 1, id: 'c-1', ok: false, reason: 'compressor_wait', retry_after_s: 135 })
    expect(bodies(answer)[1]).toMatchObject({
      type: 'cmd_refused',
      detail: { reason: 'compressor_wait', source: 'app', id: 'c-1', retry_after_s: 135 },
    })
  })
  test('OFF is allowed during the rest, and starts a new one', () => {
    expect(bodies(cmd(buildAcSet('c-1', 'off'), START + 1000))[1]).toMatchObject({ compressor_wait_s: 180 })
    expect(bodies(cmd(buildAcSet('c-2', 'on'), START + 180_999))[0]).toMatchObject({ retry_after_s: 1 })
    expect(bodies(cmd(buildAcSet('c-3', 'on'), START + 181_000))[0]).toMatchObject({ ok: true })
  })
  test('less than 2 s after any other command, also from the button: too_fast', () => {
    device.pressAcButton('on', READY)
    expect(bodies(cmd(buildAcSet('c-1', 'off'), READY + 500))[0]).toMatchObject({
      ok: false,
      reason: 'too_fast',
      retry_after_s: 2,
    })
    expect(bodies(cmd(buildAcSet('c-2', 'off'), READY + 2000))[0]).toMatchObject({ ok: true })
  })
  test('without learned codes: no_code, before every other rule', () => {
    device.toggleCodes()
    const answer = bodies(cmd(buildAcSet('c-1', 'on'), START + 1000))[0]
    expect(answer).toEqual({ v: 1, id: 'c-1', ok: false, reason: 'no_code' })
    device.toggleCodes()
    expect(bodies(cmd(buildAcSet('c-2', 'on')))[0]).toMatchObject({ ok: true })
  })
  test.each([
    ['mode', { mode: null }, 'unsupported'],
    ['setpoint', { setpoint_c: 24 }, 'unsupported'],
    ['fan', { fan: 'auto' }, 'unsupported'],
    ['a wrong version', { v: 2 }, 'invalid'],
    ['a wrong power', { power: 'toggle' }, 'invalid'],
    ['another type', { type: 'reboot' }, 'invalid'],
    ['ir_send', { type: 'ir_send', code_name: 'tv' }, 'unsupported'],
    ['ir_learn', { type: 'ir_learn', code_name: 'tv' }, 'unsupported'],
  ])('refuses %s', (_, change, reason) => {
    const answer = cmd({ v: 1, id: 'c-1', type: 'ac_set', power: 'on', ...change })
    expect(kinds(answer)).toEqual(['cmd/result', 'event'])
    expect(bodies(answer)[0]).toEqual({ v: 1, id: 'c-1', ok: false, reason })
  })
  test.each([
    ['no JSON', '{'],
    ['a list', '[]'],
    ['no id', { v: 1, type: 'ac_set', power: 'on' }],
    ['an id of 33 characters', { v: 1, id: 'c'.repeat(33), type: 'ac_set', power: 'on' }],
    ['more than 512 bytes', { v: 1, id: 'c-1', type: 'ac_set', power: 'on', x: 'x'.repeat(512) }],
  ])('%s: no answer, and nothing happens', (_, payload) => {
    expect(cmd(payload)).toEqual([])
    expect(device.state(READY).body).toMatchObject({ ac: { power: 'unknown' } })
  })
  test('a retained command is ignored', () => {
    expect(cmd(buildAcSet('c-1', 'on'), READY, true)).toEqual([])
    expect(device.state(READY).body).toMatchObject({ ac: { power: 'unknown' } })
  })
  test('ping', () => {
    expect(bodies(cmd({ v: 1, id: 'c-1', type: 'ping' }))).toEqual([{ v: 1, id: 'c-1', ok: true }])
  })
})

describe('config', () => {
  const wanted = { empty_off: false, empty_timeout_s: 1800, quiet_mode: true }
  const inUse = () => {
    const [, state, current] = bodies(device.connect(READY))
    return { state, current }
  }
  test('applied values are in config/current and in state', () => {
    const answer = config(buildConfig(wanted))
    fits(answer)
    expect(kinds(answer)).toEqual(['config/current', 'state', 'config/current'])
    expect(bodies(answer)[0]).toEqual({ v: 1, ...wanted, ignored: [] })
    expect(bodies(answer)[1]).toMatchObject({
      automation: { empty_off: false, empty_timeout_s: 1800 },
      quiet_mode: true,
    })
  })
  test('the retained one is applied too, and the same values again change nothing', () => {
    expect(kinds(config(buildConfig(wanted), READY, true))).toEqual(['config/current', 'state', 'config/current'])
    expect(kinds(config(buildConfig(wanted), READY, true))).toEqual(['config/current'])
  })
  test('names the fields that it ignores', () => {
    const answer = config({ v: 1, quiet_mode: true, schedules: [], screen_off_when_dark: true, other: 1 })
    expect(bodies(answer)[0]!.ignored).toEqual(['screen_off_when_dark', 'schedules'])
  })
  test.each([
    ['v', { ...wanted, v: 2 }],
    ['empty_off', { v: 1, ...wanted, empty_off: 1 }],
    ['empty_timeout_s', { v: 1, ...wanted, empty_timeout_s: 299 }],
    ['empty_timeout_s', { v: 1, ...wanted, empty_timeout_s: 7201 }],
    ['quiet_mode', { v: 1, ...wanted, quiet_mode: null }],
  ])('all or nothing: a wrong %s is an event, and no setting changes', (field, payload) => {
    const before = inUse()
    const answer = config(payload)
    fits(answer)
    expect(kinds(answer)).toEqual(['event'])
    expect(bodies(answer)[0]).toMatchObject({
      type: 'cmd_refused',
      detail: { reason: 'invalid', source: 'app', field },
    })
    expect(bodies(answer)[0]!.detail).not.toHaveProperty('id')
    expect(inUse()).toEqual(before)
  })
  test('no JSON is refused without a field, and more than 512 bytes is dropped', () => {
    expect(bodies(config('{'))[0]!.detail).toEqual({ reason: 'invalid', source: 'app' })
    expect(config({ v: 1, ...wanted, schedules: 'x'.repeat(512) })).toEqual([])
  })
  test('starts with the defaults again', () => {
    config(buildConfig(wanted))
    device = new DeviceSimulator('aura-01', () => 0.5)
    expect(inUse().current).toMatchObject({ empty_off: true, empty_timeout_s: 900, quiet_mode: false })
  })
})

test('the settings menu on the device sends state and config/current, also an unusual timeout', () => {
  const answer = device.changeSettings({ empty_timeout_s: 120 }, READY)
  fits(answer)
  expect(kinds(answer)).toEqual(['state', 'config/current'])
  expect(bodies(answer)[1]).toMatchObject({ empty_off: true, empty_timeout_s: 120, quiet_mode: false })
})

test('a silent device receives and does nothing', () => {
  device.toggleSilent()
  expect(cmd(buildAcSet('c-1', 'on'))).toEqual([])
  expect(config(buildConfig({ empty_off: false, empty_timeout_s: 300, quiet_mode: true }))).toEqual([])
  device.toggleSilent()
  expect(kinds(cmd(buildAcSet('c-2', 'on')))).toEqual(['cmd/result', 'state'])
})

test('the button on the device follows the same rules, and sends nothing when refused', () => {
  device.toggleCodes()
  expect(device.pressAcButton('off', READY)).toMatchObject({ messages: [], refused: 'no_code' })
  device.toggleCodes()
  expect(device.pressAcButton('off', READY)).toMatchObject({ refused: null })
  expect(device.pressAcButton('off', READY + 1000)).toMatchObject({ messages: [], refused: 'too_fast' })
})
