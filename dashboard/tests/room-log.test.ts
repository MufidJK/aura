// What the room recorder keeps, where it writes it, and the times added by hand.
import { appendFileSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, symlinkSync, unlinkSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join, resolve } from 'node:path'
import { afterEach, beforeEach, describe, expect, test } from 'vitest'
import { createMessageParser } from '../src/contract/parse.ts'
import { appendRecord, byHand, checkOutFolder, dayFile, keptFrom, localTime, readRecords, REPO_ROOT } from '../tools/room-log.ts'

let folder: string
beforeEach(() => {
  folder = mkdtempSync(join(tmpdir(), 'aura-room-'))
})
afterEach(() => rmSync(folder, { recursive: true, force: true }))

const parse = createMessageParser('aura-01')
function kept(topic: string, body: object) {
  const result = parse(`aura/aura-01/${topic}`, JSON.stringify({ v: 1, ...body }))
  if (!result.ok) throw new Error(result.reason)
  return keptFrom(result.message)
}

const TELEMETRY = {
  ts: 1798790400,
  temp_c: 29.5,
  humidity_pct: 78,
  temp_sensor: 'dht22',
  temp_ok: true,
  lux: 4321,
  lux_ok: true,
  outlet_temp_c: 17.25,
  outlet_ok: true,
  presence: 'occupied',
  radar: { target: 'still', moving_cm: null, still_cm: 187, ok: true },
  wifi_ssid: 'somebodys-wifi',
}
const STATE = {
  ts: 1798790400,
  ac: { power: 'on', mode: 'cool', setpoint_c: 24, fan: 'auto', source: 'button', confirmed: false },
  compressor_wait_s: 0,
  automation: { empty_off: true, empty_timeout_s: 900 },
  quiet_mode: true,
  wifi_ssid: 'somebodys-wifi',
}

describe('what is kept of a message', () => {
  test('of a reading: the time of the device, temperature, humidity, and whether the sensor works', () => {
    expect(kept('telemetry', TELEMETRY)).toEqual({ kind: 'reading', ts: 1798790400, temp_c: 29.5, humidity_pct: 78, temp_ok: true })
  })
  test('a broken sensor stays broken', () => {
    expect(kept('telemetry', { ...TELEMETRY, temp_c: null, humidity_pct: null, temp_ok: false })).toEqual({
      kind: 'reading',
      ts: 1798790400,
      temp_c: null,
      humidity_pct: null,
      temp_ok: false,
    })
  })
  test('of the state: AC power and who changed it', () => {
    expect(kept('state', STATE)).toEqual({ kind: 'ac', ts: 1798790400, power: 'on', source: 'button' })
  })
  test('of the status: online or offline', () => {
    expect(kept('status', { online: true, fw: '1.0', ts: 5 })).toEqual({ kind: 'device', online: true, ts: 5 })
    expect(kept('status', { online: false })).toEqual({ kind: 'device', online: false, ts: null })
  })
  test('of the events only the original remote, which is a change of the AC', () => {
    expect(kept('event', { ts: 7, type: 'remote_seen', detail: { power: 'off' } })).toEqual({
      kind: 'ac',
      ts: 7,
      power: 'off',
      source: 'remote',
    })
    expect(kept('event', { ts: 7, type: 'auto_off', detail: { empty_for_s: 900 } })).toBeNull()
    expect(kept('event', { ts: 7, type: 'sensor_error', detail: { sensor: 'radar' } })).toBeNull()
    expect(kept('event', { ts: 7, type: 'remote_seen', detail: {} })).toBeNull()
  })
  test('nothing of the other topics', () => {
    expect(kept('config/current', { empty_off: true, empty_timeout_s: 900, quiet_mode: false, ignored: [] })).toBeNull()
    expect(kept('cmd/result', { id: 'c-1', ok: true })).toBeNull()
  })
})

describe('the folder', () => {
  const inside = [
    REPO_ROOT,
    join(REPO_ROOT, 'dashboard'),
    join(REPO_ROOT, 'dashboard', 'room-data'),
    join(REPO_ROOT, 'ai', 'cooling', 'out'),
    join(REPO_ROOT, 'not', 'there', 'yet'),
    'room-data', // relative: the tests run inside the repository
  ]
  test.each(inside)('is refused inside the repository: %s', (path) => {
    expect(() => checkOutFolder(path)).toThrow(/outside the repository/)
  })
  test.runIf(process.platform === 'win32')('is refused when only the letters are other than on disk', () => {
    expect(() => checkOutFolder(join(REPO_ROOT.toUpperCase(), 'DASHBOARD'))).toThrow(/outside the repository/)
  })
  test('is refused through a link that points into the repository', () => {
    const link = join(folder, 'link')
    symlinkSync(join(REPO_ROOT, 'dashboard', 'tools'), link, 'junction')
    try {
      expect(() => checkOutFolder(join(link, 'room'))).toThrow(/outside the repository/)
    } finally {
      unlinkSync(link) // before the folder is deleted with everything in it
    }
  })
  test('outside the repository is accepted, also when it does not exist yet', () => {
    expect(checkOutFolder(join(folder, 'room'))).toContain('room')
    // A folder next to the repository whose name starts like it.
    expect(checkOutFolder(`${REPO_ROOT}-data`)).toBe(resolve(`${REPO_ROOT}-data`))
  })
})

describe('the files', () => {
  const at = (day: number, hour: number, minute = 0) => new Date(2026, 11, day, hour, minute, 0).getTime()
  const record = { at: localTime(at(27, 21)), kind: 'recorder', online: true } as const

  test('the time is the local time with its offset', () => {
    const text = localTime(at(27, 21, 5))
    expect(text).toMatch(/^2026-12-27T21:05:00[+-]\d\d:\d\d$/)
    expect(Date.parse(text)).toBe(at(27, 21, 5))
  })
  test('one file per day, and midnight starts the next one', () => {
    appendRecord(folder, at(27, 23, 59), record)
    appendRecord(folder, at(28, 0, 0), record)
    expect(readdirSync(folder)).toEqual(['room-2026-12-27.jsonl', 'room-2026-12-28.jsonl'])
  })
  test('one line per record, and a new start adds to the same file', () => {
    appendRecord(folder, at(27, 21), record)
    appendRecord(folder, at(27, 22), record)
    expect(readFileSync(dayFile(folder, at(27, 21)), 'utf8')).toBe(`${JSON.stringify(record)}\n`.repeat(2))
  })
  test('a line that a crash cut off does not take the next one with it', () => {
    const file = dayFile(folder, at(27, 21))
    writeFileSync(file, '{"at":"2026-12-27T20:59')
    appendRecord(folder, at(27, 21), record)
    expect(readFileSync(file, 'utf8')).toBe(`{"at":"2026-12-27T20:59\n${JSON.stringify(record)}\n`)
    expect(readRecords(file)).toEqual([record])
  })
  test('a file that is not there holds nothing', () => {
    expect(readRecords(dayFile(folder, at(1, 1)))).toEqual([])
  })
})

describe('a time added by hand', () => {
  const NOW = new Date(2026, 11, 27, 22, 0, 0).getTime()

  test('is an AC change of that moment, with the source "hand"', () => {
    const entry = byHand({ power: 'on', time: '21:05' }, NOW)
    expect(entry.at).toBe(new Date(2026, 11, 27, 21, 5).getTime())
    expect(entry.record).toEqual({ at: localTime(entry.at), kind: 'ac', power: 'on', source: 'hand' })
  })
  test('can be for an earlier day, and then goes into the file of that day', () => {
    const entry = byHand({ power: 'off', time: '7:30', day: '2026-12-25' }, NOW)
    expect(entry.at).toBe(new Date(2026, 11, 25, 7, 30).getTime())
    mkdirSync(join(folder, 'x'))
    appendRecord(join(folder, 'x'), entry.at, entry.record)
    expect(readdirSync(join(folder, 'x'))).toEqual(['room-2026-12-25.jsonl'])
  })
  test.each([
    [{ power: 'On', time: '21:05' }, /"on" or "off"/],
    [{ power: 'toggle', time: '21:05' }, /"on" or "off"/],
    [{ power: 'on', time: '25:00' }, /time/],
    [{ power: 'on', time: '21:5' }, /time/],
    [{ power: 'on', time: '2105' }, /time/],
    [{ power: 'on', time: '21:05', day: '27-12-2026' }, /day/],
    [{ power: 'on', time: '21:05', day: '2026-02-30' }, /day/],
    [{ power: 'on', time: '22:05' }, /not happened yet.*--day/],
  ])('refuses %o', (input, message) => {
    expect(() => byHand(input, NOW)).toThrow(message)
  })
  test('is added at the end of the file, also when the file already has later lines', () => {
    const file = dayFile(folder, NOW)
    appendFileSync(file, '{"at":"later"}\n')
    const entry = byHand({ power: 'on', time: '21:05' }, NOW)
    appendRecord(folder, entry.at, entry.record)
    expect(readFileSync(file, 'utf8').split('\n')[1]).toBe(JSON.stringify(entry.record))
  })
})
