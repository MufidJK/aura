import { describe, expect, test } from 'vitest'
import { REASONS } from '../contract/messages.ts'
import { formatCountdown, formatDistance, formatMoment, formatTemperature, formatWhole } from './format.ts'
import { eventText, text } from './id.ts'

test('numbers use the Indonesian comma', () => {
  expect(formatTemperature(29.5)).toBe('29,5')
  expect(formatTemperature(29)).toBe('29,0')
  expect(formatWhole(78.4)).toBe('78')
  expect(formatDistance(180)).toBe('1,8 m')
})

test('a countdown reads as minutes and seconds', () => {
  expect(formatCountdown(134)).toBe('2:14')
  expect(formatCountdown(5)).toBe('0:05')
})

test('a time of today is only a time, another day also has its date', () => {
  const now = new Date(2026, 11, 22, 10, 0).getTime()
  expect(formatMoment(new Date(2026, 11, 22, 9, 5).getTime(), now)).toBe('09.05')
  expect(formatMoment(new Date(2026, 11, 21, 9, 5).getTime(), now)).toBe('21 Des 09.05')
})

describe('events', () => {
  test('every reason has its own words', () => {
    const texts = REASONS.map((reason) => eventText('cmd_refused', { reason }))
    expect(new Set(texts).size).toBe(REASONS.length)
    for (const reason of REASONS) expect(texts.join()).not.toContain(reason)
  })
  test('a reason, sensor, or type from newer firmware still gives a sentence', () => {
    expect(eventText('cmd_refused', { reason: 'new_reason' })).toBe('Perintah AC ditolak: alasannya belum dikenal')
    expect(eventText('sensor_error', { sensor: 'door' })).toBe('Sensor bermasalah')
    expect(eventText('unknown', {})).toBe('Kejadian yang belum dikenal')
  })
  test.each([
    ['remote_seen', { power: 'off' }, 'AC dimatikan lewat remote AC'],
    ['remote_seen', {}, 'Remote AC dipakai'],
    ['auto_off', { empty_for_s: 900 }, 'AC dimatikan otomatis, kamar kosong 15 menit'],
    ['auto_off', {}, 'AC dimatikan otomatis, kamar kosong'],
    ['sensor_error', { sensor: 'room' }, 'Sensor suhu bermasalah'],
    ['sensor_ok', { sensor: 'radar' }, 'Radar normal lagi'],
  ] as const)('%s %j', (type, detail, expected) => {
    expect(eventText(type, detail)).toBe(expected)
  })
})

test('the words follow the rules of DESIGN.md: no exclamation mark and no em dash', () => {
  expect(JSON.stringify(text)).not.toMatch(/[!\u2014]/)
})
