// The forecast of the dashboard must say the same as the one that was tested in ai/cooling.
import { readFileSync } from 'node:fs'
import { join } from 'node:path'
import { describe, expect, test } from 'vitest'
import { forecastAhead, HORIZONS_MIN, type EarlierSession } from '../src/forecast/forecast.ts'

const COOLING = join(import.meta.dirname, '..', '..', 'ai', 'cooling')
const readJson = (path: string) => JSON.parse(readFileSync(path, 'utf8')) as unknown

interface Case {
  name: string
  input: { minutes_since_on: number; temp_now: number | null; earlier: EarlierSession[] }
  expected: {
    temperature_c: Record<string, number>
    range_c: Record<string, [number, number]>
    earlier_sessions: number
  } | null
}

const { cases } = readJson(join(COOLING, 'forecast_cases.json')) as { cases: Case[] }

test('the model is the frozen one of ai/cooling', () => {
  expect(readJson(join(import.meta.dirname, '../src/forecast/forecast.json'))).toEqual(
    readJson(join(COOLING, 'forecast.json')),
  )
})

test('there are cases to compare with', () => {
  expect(cases.length).toBeGreaterThan(40)
})

describe.each(HORIZONS_MIN)('%i minutes ahead', (horizon) => {
  test.each(cases)('$name', ({ input, expected }) => {
    const result = forecastAhead(horizon, input.minutes_since_on, input.temp_now, input.earlier)
    if (expected === null) return expect(result).toBeNull()
    expect(result?.temperatureC).toBeCloseTo(expected.temperature_c[horizon]!, 6)
    expect(result?.lowC).toBeCloseTo(expected.range_c[horizon]![0], 6)
    expect(result?.highC).toBeCloseTo(expected.range_c[horizon]![1], 6)
    expect(result?.earlierSessions).toBe(expected.earlier_sessions)
  })
})

test('nothing is said for a time or a temperature that is not a number, or before the AC is on', () => {
  expect(forecastAhead(30, Number.NaN, 29, [])).toBeNull()
  expect(forecastAhead(30, 20, Number.NaN, [])).toBeNull()
  expect(forecastAhead(30, -1, 29, [])).toBeNull()
})
