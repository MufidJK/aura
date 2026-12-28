import { describe, expect, test } from 'vitest'
import { REASONS } from '../contract/messages.ts'
import {
  formatCountdown,
  formatDistance,
  formatMetres,
  formatMoment,
  formatSecond,
  formatTemperature,
  formatWhole,
} from './format.ts'
import {
  eventText,
  farthestZoneText,
  formatDuration,
  radarLogText,
  refusedText,
  strongestZoneText,
  text,
  zoneText,
} from './text.ts'

test('numbers use the Indonesian comma', () => {
  expect(formatTemperature(29.5)).toBe('29,5')
  expect(formatTemperature(29)).toBe('29,0')
  expect(formatWhole(78.4)).toBe('78')
  expect(formatDistance(180)).toBe('1,8 m')
})

test('the radar page has distances with two decimals and times with seconds', () => {
  expect(formatMetres(441)).toBe('4,41')
  expect(formatMetres(190)).toBe('1,90')
  expect(formatSecond(new Date(2026, 11, 23, 14, 18, 7).getTime())).toBe('14.18.07')
  expect(formatSecond(new Date(2026, 11, 23, 0, 0, 0).getTime())).toBe('00.00.00')
})

test('a countdown reads as minutes and seconds', () => {
  expect(formatCountdown(134)).toBe('2:14')
  expect(formatCountdown(5)).toBe('0:05')
})

test.each([
  [300, '5 menit'],
  [420, '7 menit'],
  [3600, '1 jam'],
  [5400, '90 menit'],
  [7200, '2 jam'],
  [90, '1 menit 30 detik'],
  [45, '45 detik'],
])('%i s is "%s"', (seconds, words) => {
  expect(formatDuration(seconds)).toBe(words)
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
    ['ac_changed', { power: 'on', source: 'button' }, 'AC dinyalakan lewat tombol di alat'],
    ['ac_changed', { power: 'off', source: 'app' }, 'AC dimatikan lewat aplikasi'],
    ['ac_changed', { power: 'off', source: 'local' }, 'AC dimatikan lewat konsol alat'],
    ['cmd_refused', { reason: 'no_code', source: 'app', id: 'c-1' }, 'Perintah AC ditolak: kode remote AC belum direkam di alat'],
    ['cmd_refused', { reason: 'invalid', source: 'app' }, 'Setelan ditolak: isi perintah tidak benar'],
    ['cmd_refused', { reason: 'sensor_error', source: 'automation' }, 'AC tidak dimatikan otomatis: radar bermasalah'],
    ['cmd_refused', { reason: 'automation_on', source: 'automation' }, 'Perintah AC ditolak: mode otomatis tidak boleh menyalakan AC'],
  ] as const)('%s %j', (type, detail, expected) => {
    expect(eventText(type, detail)).toBe(expected)
  })
})

describe('a refused command', () => {
  test('says what did not happen, why, and when to try again', () => {
    expect(refusedText('off', 'too_fast', 12)).toBe(
      'AC belum dimatikan: terlalu cepat setelah perintah sebelumnya. Coba lagi dalam 0:12.',
    )
    expect(refusedText('on', 'compressor_wait', 0)).toBe('AC belum dinyalakan: jeda 3 menit untuk kompresor belum selesai.')
  })
  test('without a learned code it says what to do', () => {
    expect(refusedText('on', 'no_code', 0)).toBe(
      'AC belum dinyalakan: kode remote AC belum direkam di alat. Rekam kode remote di alat dulu.',
    )
  })
  test.each([null, 'new_reason', 'constructor'])('reason %j still gives a sentence', (reason) => {
    expect(refusedText('on', reason, 0)).toBe('AC belum dinyalakan: alasannya belum dikenal.')
  })
})

describe('radar', () => {
  test('a zone with and without a limit', () => {
    expect(zoneText(3, 5, 30)).toBe('Zona 3: energi 5, batas 30')
    expect(zoneText(0, 0, 0)).toBe('Zona 0: energi 0, tidak dipakai')
    expect(strongestZoneText(6, 86, 15)).toBe('Terkuat di zona 6: energi 86, batas 15')
  })
  test('a zone whose limit nobody knows: no claim about it', () => {
    expect(zoneText(3, 5, null)).toBe('Zona 3: energi 5')
    expect(strongestZoneText(6, 86, null)).toBe('Terkuat di zona 6: energi 86')
  })
  test('the farthest zone with its distance, and two of them when they differ', () => {
    expect(farthestZoneText(8, 8)).toBe('8 (6 m)')
    expect(farthestZoneText(8, 6)).toBe('8 (6 m) dan 6 (4,5 m)')
    expect(farthestZoneText(7, 7)).toBe('7 (5,25 m)')
  })
  test('the light now and the highest one', () => {
    expect(text.radar.times.now(text.radar.times.highest('120 lux', '1.234 lux'))).toBe(
      'Sekarang: 120 lux, tertinggi: 1.234 lux',
    )
  })
  test('a line of the log has only the kinds that were detected', () => {
    const move = [{ zone: 5, energy: 38, limit: 15 }, { zone: 6, energy: 87, limit: 15 }]
    const still = [{ zone: 6, energy: 48, limit: 20 }]
    expect(radarLogText('moving', move, still)).toBe('Gerak 5: 38 (15), 6: 87 (15). Diam 6: 48 (20)')
    expect(radarLogText('still', [], still)).toBe('Diam 6: 48 (20)')
    expect(radarLogText('moving', move, [])).toBe('Gerak 5: 38 (15), 6: 87 (15)')
    expect(radarLogText('empty', [], [])).toBe('Tidak ada yang terdeteksi')
  })
  test('somebody without a zone in the log is never "nobody"', () => {
    expect(radarLogText('moving', [], [])).toBe('Bergerak')
    expect(radarLogText('still', [], [])).toBe('Diam')
  })
})

test('the words follow the rules of DESIGN.md: no exclamation mark and no em dash', () => {
  expect(JSON.stringify(text)).not.toMatch(/[!\u2014]/)
})
