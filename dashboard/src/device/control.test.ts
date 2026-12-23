import { describe, expect, test } from 'vitest'
import * as fx from '../contract/fixtures.ts'
import type { DeviceMessage } from '../contract/messages.ts'
import { acBlock, followCommand, giveUp, isWaiting, onWaitSeconds, retrySeconds, type AcCommand } from './control.ts'
import { connectionLost, initialDeviceState, reduce, type DeviceState } from './reduce.ts'

const T0 = 1798790400_000
const msg = (kind: DeviceMessage['kind'], body: object) => ({ kind, body }) as DeviceMessage
const online = msg('status', fx.online)
const ac = (power: string, wait = 0) =>
  msg('state', { ...fx.state, compressor_wait_s: wait, ac: { ...fx.state.ac, power } })
const device = (...messages: DeviceMessage[]) =>
  messages.reduce<DeviceState>((state, message) => reduce(state, message, T0, false), initialDeviceState)

const sending: AcCommand = { phase: 'sending', id: 'c-1', power: 'on' }
const refused = (power: 'on' | 'off', reason: string, retryAfterS: number): AcCommand => ({
  phase: 'refused',
  id: 'c-1',
  power,
  reason,
  retryAfterS,
  at: T0,
})
const block = (power: 'on' | 'off', state: DeviceState, { command = null as AcCommand | null, connected = true, now = T0 } = {}) =>
  acBlock(power, command, state, connected, now)

describe('what the button may do', () => {
  test.each(['on', 'off', 'unknown'])('connected, online, AC %s, nothing waiting: both commands', (power) => {
    expect(block('on', device(online, ac(power)))).toBeNull()
    expect(block('off', device(online, ac(power)))).toBeNull()
  })
  test.each(['on', 'off'] as const)('%s needs a connection, an online device, and a first state', (power) => {
    expect(block(power, device(online, ac('unknown')), { connected: false })).toBe('disconnected')
    expect(block(power, device(msg('status', fx.offline), ac('unknown')))).toBe('offline')
    expect(block(power, connectionLost(device(online, ac('unknown'))))).toBe('offline')
    expect(block(power, device(online))).toBe('no_state')
  })
  test('no second command while one is waiting, in both directions', () => {
    const state = device(online, ac('unknown'))
    for (const phase of ['sending', 'settling'] as const) {
      const command: AcCommand = { phase, id: 'c-1', power: 'on' }
      expect(block('on', state, { command })).toBe('waiting')
      expect(block('off', state, { command })).toBe('waiting')
    }
  })
  test('for 2 s after an accepted command nothing can be sent, so a double tap is not an opposite command', () => {
    const command: AcCommand = { phase: 'accepted', id: 'c-1', power: 'on', at: T0 }
    const state = device(online, ac('on'))
    expect(block('off', state, { command })).toBe('settled')
    expect(block('off', state, { command, now: T0 + 1999 })).toBe('settled')
    expect(block('off', state, { command, now: T0 + 2000 })).toBeNull()
    // The clock of the screen ticks once per second. A clock that jumped back locks nothing.
    expect(block('off', state, { command, now: T0 - 900 })).toBe('settled')
    expect(block('off', state, { command, now: T0 - 60_000 })).toBeNull()
  })
  test.each([
    ['unknown', { phase: 'unknown', id: 'c-1', power: 'on' }],
    ['not sent', { phase: 'not_sent', power: 'on' }],
  ] as [string, AcCommand][])('after "%s" it is free again', (_, command) => {
    expect(block('on', device(online, ac('off')), { command })).toBeNull()
  })
  test('the countdown blocks "on" until the last second is over', () => {
    const state = device(online, ac('off', 180))
    expect(block('on', state)).toBe('resting')
    expect(block('on', state, { now: T0 + 179_000 })).toBe('resting')
    expect(onWaitSeconds(null, state, T0 + 179_000)).toBe(1)
    expect(block('on', state, { now: T0 + 180_000 })).toBeNull()
    expect(onWaitSeconds(null, state, T0 + 180_000)).toBe(0)
  })
  test('the countdown never blocks "off"', () => {
    expect(block('off', device(online, ac('unknown', 180)))).toBeNull()
    expect(block('off', device(online, ac('on', 180)))).toBeNull()
  })
  test('a refusal with a time locks only the refused button, until the time is over', () => {
    const state = device(online, ac('unknown'))
    const command = refused('off', 'too_fast', 2)
    expect(block('off', state, { command, now: T0 + 1000 })).toBe('retry')
    expect(retrySeconds(command, T0 + 1000)).toBe(1)
    expect(block('on', state, { command, now: T0 + 1000 })).toBeNull()
    expect(block('off', state, { command, now: T0 + 2000 })).toBeNull()
    expect(retrySeconds(command, T0 + 2000)).toBe(0)
  })
  test('a refusal for the compressor is the countdown of the button, if it is the longer one', () => {
    const command = refused('on', 'compressor_wait', 95)
    expect(onWaitSeconds(command, device(online, ac('off')), T0)).toBe(95)
    expect(onWaitSeconds(command, device(online, ac('off', 120)), T0)).toBe(120)
    expect(block('on', device(online, ac('off')), { command })).toBe('resting')
  })
  test('a clock that jumps back does not make the time longer', () => {
    expect(retrySeconds(refused('off', 'too_fast', 2), T0 - 60_000)).toBe(2)
  })
})

describe('the answer to a command', () => {
  const result = (body: object) => msg('cmd/result', { v: 1, id: 'c-1', ...body })
  const follow = (command: AcCommand | null, message: DeviceMessage, state: DeviceState, retained = false) =>
    followCommand(command, message, state, retained, T0 + 500)

  test('ok: waits for the state, so the button does not jump back', () => {
    const settling = follow(sending, result({ ok: true }), device(online, ac('off')))
    expect(settling).toEqual({ phase: 'settling', id: 'c-1', power: 'on' })
    expect(isWaiting(settling)).toBe(true)
    expect(follow(settling, ac('off'), device(online, ac('off')))).toBe(settling)
    expect(follow(settling, ac('on'), device(online, ac('on')))).toEqual({
      phase: 'accepted',
      id: 'c-1',
      power: 'on',
      at: T0 + 500,
    })
  })
  test('ok, and the AC is already in the requested state: done', () => {
    expect(follow(sending, result({ ok: true }), device(online, ac('on')))).toMatchObject({ phase: 'accepted' })
  })
  test('the state alone is not an answer: another member can have done it', () => {
    expect(follow(sending, ac('on'), device(online, ac('on')))).toBe(sending)
  })
  test('not ok: the reason and the time', () => {
    expect(follow(sending, result({ ok: false, reason: 'compressor_wait', retry_after_s: 95 }), device(online))).toEqual({
      ...refused('on', 'compressor_wait', 95),
      at: T0 + 500,
    })
  })
  test('not ok, with a word from newer firmware, or without any reason', () => {
    expect(follow(sending, result({ ok: false, reason: 'moon' }), device(online))).toMatchObject({ reason: 'moon', retryAfterS: 0 })
    expect(follow(sending, result({ ok: false }), device(online))).toMatchObject({ phase: 'refused', reason: null })
  })
  test('the answer to another member is ignored', () => {
    expect(follow(sending, result({ id: 'c-2', ok: true }), device(online, ac('on')))).toBe(sending)
    expect(follow(null, result({ ok: true }), device(online, ac('on')))).toBeNull()
  })
  test('a retained answer is old, so it is ignored', () => {
    expect(follow(sending, result({ ok: true }), device(online, ac('on')), true)).toBe(sending)
  })
  test('no answer: unknown, and the button is free', () => {
    const unknown = giveUp(sending, T0 + 10_000)
    expect(unknown).toEqual({ phase: 'unknown', id: 'c-1', power: 'on' })
    expect(isWaiting(unknown)).toBe(false)
  })
  test('accepted, but the state never came: it is still accepted', () => {
    expect(giveUp({ phase: 'settling', id: 'c-1', power: 'on' }, T0 + 10_000)).toMatchObject({ phase: 'accepted', at: T0 + 10_000 })
  })
  test('giving up changes nothing that has already ended', () => {
    const done = refused('on', 'no_code', 0)
    expect(giveUp(done, T0)).toBe(done)
    expect(giveUp(null, T0)).toBeNull()
  })
  test('a late answer replaces "unknown", and locks nothing', () => {
    const unknown = giveUp(sending, T0)
    expect(follow(unknown, result({ ok: true }), device(online, ac('off')))).toMatchObject({ phase: 'accepted' })
    expect(follow(unknown, result({ ok: false, reason: 'no_code' }), device(online))).toMatchObject({ phase: 'refused' })
  })
  test.each([
    ['refused', refused('on', 'no_code', 0)],
    ['unknown', { phase: 'unknown', id: 'c-1', power: 'on' }],
    ['not sent', { phase: 'not_sent', power: 'on' }],
  ] as [string, AcCommand][])('"%s" is old news once the AC is in the requested state', (_, command) => {
    expect(follow(command, ac('on'), device(online, ac('on')))).toBeNull()
    // Also after a reconnect, where the state is a retained one.
    expect(follow(command, ac('on'), device(online, ac('on')), true)).toBeNull()
    expect(follow(command, ac('off'), device(online, ac('off')))).toBe(command)
    expect(follow(command, online, device(online, ac('on')))).toBe(command)
  })
  test('a second answer to the same command changes nothing', () => {
    const done = refused('on', 'no_code', 0)
    expect(follow(done, result({ ok: true }), device(online, ac('on')))).toBe(done)
  })
})
