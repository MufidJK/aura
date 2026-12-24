import { describe, expect, test } from 'vitest'
import * as fx from '../contract/fixtures.ts'
import type { RadarLiveMessage, RadarSetup } from '../contract/messages.ts'
import { framesUntil, limitsOf, toFrame } from './live.ts'

const T0 = 1798790400_000
const AT = T0 + 7_123
const live = (change: object = {}) => toFrame({ ...fx.radarLive, ...change } as RadarLiveMessage, AT)
const setup = (change: object = {}) => limitsOf({ ...fx.radarSetup, ...change } as RadarSetup)

describe('one live message', () => {
  test('its time is the arrival, also without a device clock', () => {
    const frame = {
      at: AT,
      ok: true,
      distanceCm: 180,
      moving: false,
      still: true,
      moveEnergy: fx.radarLive.move_energy,
      stillEnergy: fx.radarLive.still_energy,
      lux: 120,
    }
    expect(live()).toEqual(frame)
    expect(live({ ts: null })).toEqual(frame)
  })
  test.each([
    ['moving', true, false, 75],
    ['still', false, true, 120],
    ['both', true, true, 75],
    ['none', false, false, null],
  ])('target "%s"', (target, moving, still, distanceCm) => {
    expect(live({ target, moving_cm: 75, still_cm: 120 })).toMatchObject({ moving, still, distanceCm })
  })
  test('the target decides, not the energies', () => {
    expect(live({ target: 'none', still_cm: null, still_energy: Array(9).fill(100) })).toMatchObject({ still: false })
  })
  test('missing energies stay missing', () => {
    expect(live({ move_energy: null, still_energy: null })).toMatchObject({
      ok: true,
      still: true,
      moveEnergy: null,
      stillEnergy: null,
    })
  })
  test('a failed light sensor has no value, whatever the number is', () => {
    expect(live({ lux_ok: false }).lux).toBeNull()
    expect(live({ lux: 0 }).lux).toBe(0)
  })
  test('a radar in error gives nothing, but the light stays', () => {
    expect(toFrame(fx.radarLiveError as RadarLiveMessage, AT)).toEqual({
      at: AT,
      ok: false,
      distanceCm: null,
      moving: false,
      still: false,
      moveEnergy: null,
      stillEnergy: null,
      lux: 120,
    })
  })
})

describe('the limits', () => {
  test('of the radar', () => {
    expect(setup()).toEqual({ move: fx.radarSetup.move_limits, still: fx.radarSetup.still_limits })
  })
  test('zones behind the farthest one are not used, each side on its own', () => {
    expect(setup({ max_move_zone: 4, max_still_zone: 2 })).toEqual({
      move: [50, 50, 40, 30, 20, 0, 0, 0, 0],
      still: [0, 0, 40, 0, 0, 0, 0, 0, 0],
    })
  })
  test('unknown without a setup, or when the radar did not answer', () => {
    expect(limitsOf(null)).toBeNull()
    expect(limitsOf(fx.radarSetupUnknown as RadarSetup)).toBeNull()
  })
})

test('the frames of the last 2 minutes, and none from a clock that was ahead', () => {
  const frames = [0, 1, 60, 121, 123, 124].map((second) => ({ ...live(), at: T0 + second * 1000 }))
  const seconds = framesUntil(frames, T0 + 121_000).map(({ at }) => (at - T0) / 1000)
  expect(seconds).toEqual([1, 60, 121, 123])
})
