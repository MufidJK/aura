import { expect, test } from 'vitest'
import { detectedZones, isDetected } from './detect.ts'

test.each([
  [29, 30, false],
  [30, 30, true],
  [31, 30, true],
  [0, 0, false],
  [100, 0, false],
])('energy %i with limit %i: %s', (energy, limit, detected) => {
  expect(isDetected(energy, limit)).toBe(detected)
})

test('the detected zones, with their energy and limit', () => {
  expect(detectedZones([90, 40, 39, 87], [0, 40, 40, 15])).toEqual([
    { zone: 1, energy: 40, limit: 40 },
    { zone: 3, energy: 87, limit: 15 },
  ])
  expect(detectedZones([1, 2], [15, 15])).toEqual([])
})

test('nothing is known to be detected without the energies or without the limits', () => {
  expect(detectedZones(null, [15, 15])).toEqual([])
  expect(detectedZones([90, 90], null)).toEqual([])
})
