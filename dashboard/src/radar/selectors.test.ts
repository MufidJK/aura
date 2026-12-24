import { describe, expect, test } from 'vitest'
import { linePieces, rangeOf, strongestZone, timePoints } from './selectors.ts'
import type { RadarFrame } from './types.ts'

const T0 = 1798790400_000
const points = (...list: [number, number | null][]) =>
  list.map(([s, value]) => ({ at: T0 + s * 1000, ok: true, value }))
const piece = (...list: [number, number][]) => list.map(([s, value]) => ({ at: T0 + s * 1000, value }))

test('the strongest zone, the first one when equal', () => {
  expect(strongestZone([3, 9, 86, 12])).toBe(2)
  expect(strongestZone([3, 86, 86, 12])).toBe(1)
  expect(strongestZone([0, 0, 0])).toBe(0)
})

test('the smallest and largest value, without the moments that have none', () => {
  expect(rangeOf(points([0, 190], [1, null], [2, 441], [3, 12]))).toEqual({ min: 12, max: 441 })
  expect(rangeOf(points([0, 0]))).toEqual({ min: 0, max: 0 })
  expect(rangeOf(points([0, null]))).toBeNull()
  expect(rangeOf([])).toBeNull()
})

describe('the pieces of a line', () => {
  test('a new piece after a moment without a value', () => {
    expect(linePieces(points([0, null], [1, 5], [2, 0], [3, null], [4, null], [5, 7], [6, null]))).toEqual([
      piece([1, 5], [2, 0]),
      piece([5, 7]),
    ])
  })
  test('a new piece after more than 3 s, not after exactly 3 s', () => {
    expect(linePieces(points([0, 1], [3, 2], [6.001, 3]))).toEqual([piece([0, 1], [3, 2]), piece([6.001, 3])])
  })
  test('nothing to draw', () => {
    expect(linePieces([])).toEqual([])
    expect(linePieces(points([0, null]))).toEqual([])
  })
})

describe('the points of a time chart', () => {
  const frame = (second: number, change: Partial<RadarFrame> = {}): RadarFrame => ({
    at: T0 + second * 1000,
    ok: true,
    distanceCm: 190,
    moving: false,
    still: true,
    moveEnergy: null,
    stillEnergy: null,
    lux: 120,
    ...change,
  })
  const frames = [
    frame(0),
    frame(1, { distanceCm: null, still: false }),
    // Even if a frame in error had a distance, it is not shown.
    frame(2, { ok: false }),
    frame(3),
  ]
  test('nothing detected is known, an error is not', () => {
    expect(timePoints(frames, ({ distanceCm }) => distanceCm)).toEqual([
      { at: T0, ok: true, value: 190 },
      { at: T0 + 1000, ok: true, value: null },
      { at: T0 + 2000, ok: false, value: null },
      { at: T0 + 3000, ok: true, value: 190 },
    ])
  })
  test('an error is a gap in the light too', () => {
    const light = timePoints(frames, ({ lux }) => lux)
    expect(light[2]).toEqual({ at: T0 + 2000, ok: false, value: null })
    expect(linePieces(light)).toEqual([piece([0, 120], [1, 120]), piece([3, 120])])
  })
})
