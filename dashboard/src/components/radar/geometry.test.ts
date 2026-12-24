import { describe, expect, test } from 'vitest'
import {
  axisTop,
  limitPath,
  linePath,
  nearestTime,
  nearestZone,
  timePlot,
  timeX,
  yOf,
  zonePlot,
  zoneX,
} from './geometry.ts'

const T0 = 1_800_000_000_000
const point = (secondsAgo: number) => ({ at: T0 - secondsAgo * 1000, ok: true, value: 1 })

describe('zones', () => {
  const plot = zonePlot(394) // 40 px for each zone

  test('every zone is in the middle of its part', () => {
    expect(zoneX(plot, 0)).toBe(54)
    expect(zoneX(plot, 8)).toBe(374)
  })

  test('the nearest zone, also outside the lines', () => {
    expect(nearestZone(plot, 54)).toBe(0)
    expect(nearestZone(plot, 73)).toBe(0)
    expect(nearestZone(plot, 75)).toBe(1)
    expect(nearestZone(plot, -20)).toBe(0)
    expect(nearestZone(plot, 394)).toBe(8)
  })

  test('the limit has a gap at a zone that is not used', () => {
    expect(limitPath(plot, [0, 0, 50, 50, 0, 100, 100, 0, 0])).toBe('M134 78L174 78M254 8L294 8')
  })
})

test('a value is between the lowest and the highest line, and stays there', () => {
  const plot = zonePlot(394)
  expect([0, 50, 100, 130].map((value) => yOf(plot, value, 100))).toEqual([148, 78, 8, 8])
})

describe('time', () => {
  const plot = timePlot(282, '6') // 240 px for 120 s

  test('the place comes from the time, and the newest is at the right end', () => {
    expect(timeX(plot, T0, T0)).toBe(274)
    expect(timeX(plot, T0 - 60_000, T0)).toBe(154)
    expect(timeX(plot, T0 - 120_000, T0)).toBe(34)
  })

  test('the nearest moment is searched by time, not by number', () => {
    const points = [point(100), point(20), point(1), point(0)]
    expect(nearestTime(plot, points, 34)).toBe(T0 - 100_000)
    expect(nearestTime(plot, points, 160)).toBe(T0 - 20_000)
    expect(nearestTime(plot, points, 110)).toBe(T0 - 100_000)
    expect(nearestTime(plot, points, 500)).toBe(T0)
    expect(nearestTime(plot, [], 100)).toBeNull()
  })

  test('a long label gets more room', () => {
    expect(timePlot(282, '200').left).toBe(34)
    expect(timePlot(282, '100.000').left).toBeGreaterThan(60)
  })
})

test('the top of the axis', () => {
  expect(axisTop('distance', 900)).toBe(600)
  expect([0, 90, 200, 201, 501, 1001, 2001, 5001, 10_001, 200_000].map((lux) => axisTop('lux', lux))).toEqual([
    200, 200, 200, 500, 1000, 2000, 5000, 10_000, 100_000, 100_000,
  ])
})

test('one point alone is still a line that can be seen', () => {
  expect(linePath([[1, 2], [3, 4]])).toBe('M1 2L3 4')
  expect(linePath([[1, 2]])).toBe('M1 2h0')
  expect(linePath([])).toBe('')
})
