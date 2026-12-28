import { readFileSync } from 'node:fs'
import { afterEach, beforeEach, describe, expect, test, vi } from 'vitest'
import { formatDistance, formatMoment, formatSecond, formatTemperature, formatWhole } from './format.ts'
import { applyLanguage, chooseLanguage, getLanguage, loadLanguage } from './language.ts'
import { eventText, formatDuration, radarDistanceText, refusedText, text } from './text.ts'

const page = readFileSync('index.html', 'utf8')
const beforePaint = readFileSync('public/theme.js', 'utf8')
const runBeforePaint = () => new Function(beforePaint)()

beforeEach(() => {
  document.documentElement.lang = page.match(/<html lang="(\w+)">/)![1]!
})
afterEach(() => {
  vi.restoreAllMocks()
  localStorage.clear()
  applyLanguage('id')
})

test('Indonesian for everybody at first, whatever the browser speaks', () => {
  vi.spyOn(window.navigator, 'language', 'get').mockReturnValue('en-US')
  vi.spyOn(window.navigator, 'languages', 'get').mockReturnValue(['en-US'])
  expect(loadLanguage()).toBe('id')
  runBeforePaint()
  expect(document.documentElement.lang).toBe('id')
})

test('a choice is saved, and the script before the first paint sets the same lang', () => {
  chooseLanguage('en')
  expect(localStorage.getItem('aura.language')).toBe('en')
  expect(document.documentElement.lang).toBe('en')
  document.documentElement.lang = 'id'
  expect(loadLanguage()).toBe('en')
  runBeforePaint()
  expect(document.documentElement.lang).toBe('en')

  chooseLanguage('id')
  expect(localStorage.getItem('aura.language')).toBeNull()
  runBeforePaint()
  expect(document.documentElement.lang).toBe('id')
})

test('a broken value is Indonesian, for both', () => {
  localStorage.setItem('aura.language', 'en"><script>')
  expect(loadLanguage()).toBe('id')
  runBeforePaint()
  expect(document.documentElement.lang).toBe('id')
})

test('blocked storage: the choice still works for the open page', () => {
  vi.spyOn(window, 'localStorage', 'get').mockImplementation(() => {
    throw new Error('blocked')
  })
  expect(runBeforePaint).not.toThrow()
  expect(loadLanguage()).toBe('id')
  chooseLanguage('en')
  expect(getLanguage()).toBe('en')
  expect(text.nav.settings).toBe('Settings')
})

describe('the words and the numbers follow', () => {
  const at = new Date(2026, 11, 21, 9, 5, 7).getTime()
  const today = new Date(2026, 11, 23, 14, 18).getTime()

  test('Indonesian', () => {
    expect(text.nav.room).toBe('Kamar')
    expect(formatTemperature(29.5)).toBe('29,5')
    expect(formatDistance(180)).toBe('1,8 m')
    expect(formatWhole(100_000)).toBe('100.000')
    expect(formatSecond(at)).toBe('09.05.07')
    expect(formatMoment(at, today)).toBe('21 Des 09.05')
  })

  test('English, with a decimal point and a 24-hour clock', () => {
    applyLanguage('en')
    expect(text.nav.room).toBe('Room')
    expect(formatTemperature(29.5)).toBe('29.5')
    expect(formatDistance(180)).toBe('1.8 m')
    expect(formatWhole(100_000)).toBe('100,000')
    expect(formatSecond(new Date(2026, 11, 21, 21, 5, 7).getTime())).toBe('21:05:07')
    expect(formatSecond(new Date(2026, 11, 21, 0, 0, 0).getTime())).toBe('00:00:00')
    expect(formatMoment(at, today)).toBe('21 Dec 09:05')
    expect(formatMoment(today, today)).toBe('14:18')
    expect(formatDuration(90)).toBe('1 minute 30 seconds')
    expect(formatDuration(7200)).toBe('2 hours')
    expect(radarDistanceText(441)).toBe('4.41 m')
  })

  test('sentences that are put together from parts, in English', () => {
    applyLanguage('en')
    expect(refusedText('on', 'compressor_wait', 134)).toBe(
      'The AC was not turned on: the 3 minute compressor pause is not over. Try again in 2:14.',
    )
    expect(refusedText('off', 'constructor', 0)).toBe('The AC was not turned off: the reason is not known.')
    expect(eventText('ac_changed', { power: 'off', source: 'remote' })).toBe('AC turned off with the AC remote')
    expect(eventText('ac_changed', { power: 'on', source: 'toString' })).toBe('AC turned on')
    expect(eventText('sensor_error', { sensor: 'light' })).toBe('Light sensor has a problem')
    expect(eventText('cmd_refused', { reason: 'no_code', source: 'app', id: 'a1' })).toBe(
      'AC command refused: the device has not learned the AC remote code',
    )
    expect(eventText('auto_off', { empty_for_s: 900 })).toBe('AC turned off automatically, room empty for 15 minutes')
  })
})
