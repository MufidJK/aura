import { describe, expect, test } from 'vitest'
import * as fx from './fixtures.ts'
import { createMessageParser } from './parse.ts'

const parseDeviceMessage = createMessageParser('aura-01')
const T = 'aura/aura-01/'
const parse = (topic: string, value: unknown) =>
  parseDeviceMessage(T + topic, new TextEncoder().encode(JSON.stringify(value)))
const reason = (result: ReturnType<typeof parse>) => (result.ok ? 'accepted' : result.reason)

describe('messages of the contract', () => {
  test.each([
    ['status', fx.online],
    ['status', fx.offline],
    ['telemetry', fx.telemetry],
    ['state', fx.state],
    ['event', fx.autoOff],
    ['cmd/result', fx.refusedResult],
    ['cmd/result', fx.okResult],
    ['config/current', fx.currentConfig],
    ['radar/live', fx.radarLive],
    ['radar/live', fx.radarLiveError],
    ['radar/setup', fx.radarSetup],
    ['radar/setup', fx.radarSetupUnknown],
    ['cooling', fx.cooling],
    ['cooling', fx.coolingNew],
    ['update', fx.updateIdle],
    ['update', fx.updateInstalled],
    ['update', fx.updateFailed],
    ['update', fx.updateDownloading],
    ['update', fx.updateRestarting],
    ['update', fx.updateTrial],
  ])('accepts %s', (topic, value) => {
    expect(parse(topic, value)).toEqual({ ok: true, message: { kind: topic, body: value } })
  })

  test('ts may be null', () => {
    for (const [topic, value] of [
      ['status', fx.online],
      ['telemetry', fx.telemetry],
      ['state', fx.state],
      ['event', fx.autoOff],
      ['radar/live', fx.radarLive],
    ] as const) {
      expect(reason(parse(topic, { ...value, ts: null }))).toBe('accepted')
    }
  })

  test('accepts failed sensors as null, also radar.target (sent by the firmware)', () => {
    const body = {
      ...fx.telemetry,
      temp_c: null,
      humidity_pct: null,
      temp_ok: false,
      lux: null,
      lux_ok: false,
      radar: { target: null, moving_cm: null, still_cm: null, ok: false },
    }
    expect(reason(parse('telemetry', body))).toBe('accepted')
  })

  test('accepts an AC that nothing has changed since boot', () => {
    const body = { ...fx.state, ac: { ...fx.state.ac, power: 'unknown', source: null } }
    expect(reason(parse('state', body))).toBe('accepted')
  })

  test('ignores unknown extra fields', () => {
    const result = parse('telemetry', { ...fx.telemetry, co2: 400, radar: { ...fx.telemetry.radar, x: 1 } })
    expect(result).toEqual({ ok: true, message: { kind: 'telemetry', body: fx.telemetry } })
  })
})

describe('radar', () => {
  const zones = (count: number, value: unknown = 5) => Array.from({ length: count }, () => value)

  test.each<[string, string, unknown]>([
    ['no energy per zone', 'radar/live', { ...fx.radarLive, move_energy: null, still_energy: null }],
    ['energies of 0 and 255', 'radar/live', { ...fx.radarLive, move_energy: zones(9, 0), still_energy: zones(9, 255) }],
    ['nobody', 'radar/live', { ...fx.radarLive, target: 'none', still_cm: null }],
    ['a light sensor that failed', 'radar/live', { ...fx.radarLive, lux: null, lux_ok: false }],
    ['limits of 0', 'radar/setup', { ...fx.radarSetup, move_limits: zones(9, 0) }],
  ])('accepts %s', (_name, topic, value) => {
    expect(reason(parse(topic, value))).toBe('accepted')
  })

  test.each<[string, string, unknown]>([
    ['8 zones', 'radar/live', { ...fx.radarLive, move_energy: zones(8) }],
    ['10 zones', 'radar/live', { ...fx.radarLive, still_energy: zones(10) }],
    ['an energy below 0', 'radar/live', { ...fx.radarLive, move_energy: zones(9, -1) }],
    ['an energy above 255', 'radar/live', { ...fx.radarLive, move_energy: zones(9, 256) }],
    ['a text as energy', 'radar/live', { ...fx.radarLive, move_energy: zones(9, '5') }],
    ['null in a zone', 'radar/live', { ...fx.radarLive, move_energy: zones(9, null) }],
    ['only one of the two energies', 'radar/live', { ...fx.radarLive, still_energy: null }],
    ['no energies field', 'radar/live', { ...fx.radarLive, move_energy: undefined, still_energy: undefined }],
    ['an unknown target', 'radar/live', { ...fx.radarLive, target: 'sitting' }],
    ['no target although it is ok', 'radar/live', { ...fx.radarLive, target: null }],
    ['a target although the radar is in error', 'radar/live', { ...fx.radarLiveError, target: 'none' }],
    ['energies although the radar is in error', 'radar/live', { ...fx.radarLive, ok: false, target: null, still_cm: null }],
    ['8 limits', 'radar/setup', { ...fx.radarSetup, move_limits: zones(8) }],
    ['a zone that does not exist', 'radar/setup', { ...fx.radarSetup, max_still_zone: 9 }],
    ['half a zone', 'radar/setup', { ...fx.radarSetup, max_move_zone: 7.5 }],
    ['null although it is ok', 'radar/setup', { ...fx.radarSetup, still_limits: null }],
    ['a value although it is not ok', 'radar/setup', { ...fx.radarSetupUnknown, unoccupied_s: 5 }],
    ['four sessions', 'cooling', { ...fx.cooling, sessions: [[30], [30], [30], [30]] }],
    ['a temperature as text', 'cooling', { ...fx.cooling, sessions: [['30']] }],
    ['no time between two temperatures', 'cooling', { ...fx.cooling, step_min: 0 }],
    ['a download without its progress', 'update', { ...fx.updateDownloading, progress_pct: undefined }],
    ['more than all of a download', 'update', { ...fx.updateDownloading, progress_pct: 101 }],
    ['a version that is a sentence', 'update', { ...fx.updateTrial, version: 'the new one' }],
    ['a failed update without a reason', 'update', { ...fx.updateFailed, last: { version: '0.3.0', ok: false } }],
    ['a session without an end', 'cooling', { ...fx.cooling, sessions: [Array(200).fill(30)] }],
  ])('refuses %s', (_name, topic, value) => {
    expect(reason(parse(topic, value))).toBe('invalid_shape')
  })

  test('refuses an energy that is not finite', () => {
    const json = JSON.stringify(fx.radarLive).replace('72', '1e999')
    expect(reason(parseDeviceMessage(`${T}radar/live`, json))).toBe('invalid_shape')
  })
})

describe('events', () => {
  test('a type from newer firmware is kept as unknown, whatever its detail looks like', () => {
    expect(parse('event', { v: 1, ts: null, type: 'window_open', detail: { power: 5 } })).toEqual({
      ok: true,
      message: { kind: 'event', body: { v: 1, ts: null, type: 'unknown', detail: {} } },
    })
  })
  test.each(['__proto__', 'constructor', 'toString'])('type %s is only unknown', (type) => {
    const result = parse('event', { v: 1, ts: null, type })
    expect(result.ok && result.message.kind === 'event' && result.message.body.type).toBe('unknown')
  })
  test('a wrong detail in a known type rejects the message', () => {
    expect(reason(parse('event', { ...fx.autoOff, detail: { empty_for_s: 'long' } }))).toBe('invalid_shape')
  })
  test('a known type without detail is accepted', () => {
    expect(reason(parse('event', { v: 1, ts: null, type: 'boot' }))).toBe('accepted')
  })
})

describe('rejections', () => {
  const telemetry = fx.telemetry
  test.each<[string, string, unknown]>([
    ['a wrong type', 'telemetry', { ...telemetry, temp_c: '29.5' }],
    ['a missing field', 'telemetry', { ...telemetry, temp_ok: undefined }],
    ['an unknown presence', 'telemetry', { ...telemetry, presence: 'sleeping' }],
    ['an unknown power', 'state', { ...fx.state, ac: { ...fx.state.ac, power: 'maybe' } }],
    ['null where it is not allowed', 'state', { ...fx.state, compressor_wait_s: null }],
    ['a time that no calendar has', 'telemetry', { ...telemetry, ts: 1e18 }],
    ['a text that is too long', 'status', { ...fx.online, fw: 'x'.repeat(65) }],
    ['online without fw', 'status', { v: 1, online: true, ts: null }],
    ['an array', 'status', [fx.online]],
    ['null', 'status', null],
  ])('%s', (_name, topic, value) => {
    expect(reason(parse(topic, value))).toBe('invalid_shape')
  })

  test('a number that is not finite', () => {
    const json = JSON.stringify(telemetry).replace('29.5', '1e999')
    expect(reason(parseDeviceMessage(`${T}telemetry`, json))).toBe('invalid_shape')
  })

  test.each([2, 0, '1', null, undefined])('v = %j', (v) => {
    expect(reason(parse('status', { ...fx.online, v }))).toBe('unsupported_version')
  })

  test.each(['', '{', 'NaN', '{"v":1,}'])('broken JSON %j', (json) => {
    expect(reason(parseDeviceMessage(`${T}status`, json))).toBe('invalid_json')
  })

  test('bytes that are not UTF-8', () => {
    expect(reason(parseDeviceMessage(`${T}status`, new Uint8Array([0xff, 0xfe])))).toBe('invalid_json')
  })

  test('a topic of another device', () => {
    expect(reason(parseDeviceMessage('aura/aura-02/status', JSON.stringify(fx.online)))).toBe('unknown_topic')
  })

  test('the limit is 4096 bytes, not characters', () => {
    const fill = (text: string) => JSON.stringify({ ...fx.offline, x: text })
    const overhead = fill('').length
    expect(reason(parseDeviceMessage(`${T}status`, fill('x'.repeat(4096 - overhead))))).toBe('accepted')
    expect(reason(parseDeviceMessage(`${T}status`, fill('x'.repeat(4097 - overhead))))).toBe('too_large')
    expect(reason(parseDeviceMessage(`${T}status`, fill('é'.repeat(2100))))).toBe('too_large')
  })

  test('deep nesting does not throw', () => {
    const json = `{"v":1,"online":false,"x":${'['.repeat(2000)}${']'.repeat(2000)}}`
    expect(reason(parseDeviceMessage(`${T}status`, json))).toBe('accepted')
  })
})
