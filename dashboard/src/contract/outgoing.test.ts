import { describe, expect, test, vi } from 'vitest'
import { buildAcSet, buildConfig, buildRadarLive, MAX_OUTGOING_BYTES, newCommandId } from './outgoing.ts'

const bytes = (payload: string) => new TextEncoder().encode(payload).byteLength
const settings = { empty_off: true, empty_timeout_s: 900, quiet_mode: false }

describe('ac_set', () => {
  test.each(['on', 'off'] as const)('%s has the four fields of the contract and nothing else', (power) => {
    expect(JSON.parse(buildAcSet('c-7f3a', power))).toEqual({ v: 1, id: 'c-7f3a', type: 'ac_set', power })
  })
  test('is under the 512 bytes that the device accepts, also with the longest id', () => {
    expect(bytes(buildAcSet('c'.repeat(32), 'off'))).toBeLessThan(MAX_OUTGOING_BYTES)
  })
})

describe('radar_live', () => {
  test('has the three fields of the contract and nothing else', () => {
    expect(JSON.parse(buildRadarLive('c-7f3a'))).toEqual({ v: 1, id: 'c-7f3a', type: 'radar_live' })
  })
  test('is under the 512 bytes that the device accepts, also with the longest id', () => {
    expect(bytes(buildRadarLive('c'.repeat(32)))).toBeLessThan(MAX_OUTGOING_BYTES)
  })
})

describe('config', () => {
  test('has all three settings', () => {
    expect(JSON.parse(buildConfig(settings))).toEqual({ v: 1, ...settings })
  })
  test('leaves out everything else, such as the list of ignored fields', () => {
    const current = { ...settings, ignored: ['schedules'], schedules: [] }
    expect(JSON.parse(buildConfig(current))).toEqual({ v: 1, ...settings })
  })
  test.each([300, 7200])('accepts %i s', (empty_timeout_s) => {
    expect(JSON.parse(buildConfig({ ...settings, empty_timeout_s }))).toMatchObject({ empty_timeout_s })
  })
  test.each([299, 7201, 900.5, Number.NaN])('never builds a timeout of %d s', (empty_timeout_s) => {
    expect(() => buildConfig({ ...settings, empty_timeout_s })).toThrow('timeout')
  })
  test('is under the 512 bytes that the device accepts', () => {
    expect(bytes(buildConfig({ ...settings, empty_timeout_s: 7200 }))).toBeLessThan(MAX_OUTGOING_BYTES)
  })
})

describe('command id', () => {
  test('is short random hex', () => {
    const ids = Array.from({ length: 200 }, newCommandId)
    for (const id of ids) expect(id).toMatch(/^c-[0-9a-f]{16}$/)
    expect(new Set(ids).size).toBe(200)
  })
  test('needs no secure context: only getRandomValues is used', () => {
    vi.stubGlobal('crypto', { getRandomValues: (array: Uint8Array) => array.fill(10) })
    expect(newCommandId()).toBe('c-0a0a0a0a0a0a0a0a')
    vi.unstubAllGlobals()
  })
})
