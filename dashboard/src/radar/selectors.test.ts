import { describe, expect, test } from 'vitest'
import { linePieces, rangeOf, strongestZone } from './selectors.ts'

const T0 = 1798790400_000
const points = (...list: [number, number | null][]) => list.map(([s, value]) => ({ at: T0 + s * 1000, value }))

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
      points([1, 5], [2, 0]),
      points([5, 7]),
    ])
  })
  test('a new piece after more than 3 s, not after exactly 3 s', () => {
    expect(linePieces(points([0, 1], [3, 2], [6.001, 3]))).toEqual([points([0, 1], [3, 2]), points([6.001, 3])])
  })
  test('nothing to draw', () => {
    expect(linePieces([])).toEqual([])
    expect(linePieces(points([0, null]))).toEqual([])
  })
})
