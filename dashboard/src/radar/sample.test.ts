import { afterEach, beforeEach, describe, expect, test, vi } from 'vitest'
import { detectedZones } from './detect.ts'
import { frameOf, sampleFrame, sampleSource } from './sample.ts'
import { strongestZone } from './selectors.ts'
import { ZONES, type RadarFrame } from './types.ts'

const { limits } = sampleSource
// The start of a story: a whole number of rounds of 90 s.
const T0 = Math.ceil(1798790400 / 90) * 90_000
const story = Array.from({ length: 90 }, (_, second) => second)
const kindOf = (frame: RadarFrame) => (frame.moving ? 'moving' : frame.still ? 'still' : 'empty')
const expectedKind = (second: number) => {
  if (second >= 70) return 'empty'
  return second < 14 || second >= 60 || (second >= 35 && second <= 37) ? 'moving' : 'still'
}

describe('one second of the sample', () => {
  test('the same second gives the same frame, with the start of the second as its time', () => {
    expect(sampleFrame(T0 + 999)).toEqual(sampleFrame(T0))
    expect(sampleFrame(T0 + 999).at).toBe(T0)
    expect(sampleFrame(T0 + 1000).at).toBe(T0 + 1000)
  })
  test('the noise is not the same in every round', () => {
    expect(sampleFrame(T0 + 90_000 + 20_000).stillEnergy).not.toEqual(sampleFrame(T0 + 20_000).stillEnergy)
  })
  test('the limits of the device', () => {
    expect(limits.move).toEqual([50, 50, 40, 30, 20, 15, 15, 15, 15])
    expect(limits.still).toEqual([0, 0, 40, 40, 30, 30, 20, 20, 20])
  })
  test('walks in, sits, and walks out', () => {
    const middle = (second: number) => frameOf(T0 + second * 1000, () => 0.5).distanceCm
    expect([0, 7, 14, 59, 60, 65, 69].map(middle)).toEqual([460, 325, 190, 190, 190, 355, 487])
  })
  test('the strongest zone is where the person is', () => {
    expect(strongestZone(sampleFrame(T0).moveEnergy)).toBe(6)
    expect(strongestZone(sampleFrame(T0 + 20_000).stillEnergy)).toBe(3)
  })
  test('about 16 lux less when the person is close', () => {
    const lux = (second: number) => frameOf(T0 + second * 1000, () => 0).lux
    expect([0, 20, 80].map(lux)).toEqual([120, 104, 120])
  })
})

describe('the whole story, with any noise', () => {
  const extremes = [() => 0, () => 1, () => 0.5]
  const alternating = [0, 1].map((first) => () => {
    let value = first
    return () => (value = 1 - value)
  })

  test.each(story)('second %i', (second) => {
    const at = T0 + second * 1000
    const frames = [
      ...extremes.map((noise) => frameOf(at, noise)),
      ...alternating.map((make) => frameOf(at, make())),
      // Each round has other noise.
      ...Array.from({ length: 300 }, (_, round) => sampleFrame(at + round * 90_000)),
    ]
    for (const frame of frames) {
      const move = detectedZones(frame.moveEnergy, limits.move)
      const still = detectedZones(frame.stillEnergy, limits.still)
      expect(frame.moving).toBe(move.length > 0)
      expect(frame.still).toBe(still.length > 0)
      expect(frame.distanceCm === null).toBe(move.length + still.length === 0)
      expect(kindOf(frame)).toBe(expectedKind(second))

      const energies = [...frame.moveEnergy, ...frame.stillEnergy]
      expect(energies).toHaveLength(2 * ZONES)
      expect(energies.every((energy) => Number.isInteger(energy) && energy >= 0 && energy <= 100)).toBe(true)
      expect(frame.stillEnergy.slice(0, 2)).toEqual([0, 0])
    }
  })
})

test('the past is the last 120 seconds, oldest first, up to this second', () => {
  const past = sampleSource.past(T0 + 500)
  expect(past.map((frame) => frame.at)).toEqual(Array.from({ length: 120 }, (_, i) => T0 - (119 - i) * 1000))
  expect(past.at(-1)).toEqual(sampleFrame(T0))
})

describe('one frame per second', () => {
  let stop = () => {}
  let seconds: number[] = []
  const start = (at: number) => {
    vi.setSystemTime(at)
    seconds = []
    stop = sampleSource.start((frame) => {
      expect(frame).toEqual(sampleFrame(Date.now()))
      seconds.push((frame.at - T0) / 1000)
    })
  }
  beforeEach(() => {
    vi.useFakeTimers()
  })
  afterEach(() => {
    stop()
    vi.useRealTimers()
  })

  test('at each whole second, also when the page was opened in the middle of one', () => {
    start(T0 + 700)
    vi.advanceTimersByTime(299)
    expect(seconds).toEqual([])
    vi.advanceTimersByTime(1)
    expect(seconds).toEqual([1])
    vi.advanceTimersByTime(3000)
    expect(seconds).toEqual([1, 2, 3, 4])
  })
  test('a timer that is a few ms late every time does not drift', () => {
    start(T0)
    for (let second = 1; second <= 200; second++) {
      vi.advanceTimersByTime(990)
      vi.setSystemTime(Date.now() + 7) // the clock is now 7 ms ahead of the timer
      vi.advanceTimersToNextTimer()
    }
    expect(seconds).toEqual(Array.from({ length: 200 }, (_, i) => i + 1))
    expect(Date.now() % 1000).toBe(7)
  })
  test('a timer that is a few ms early skips and doubles nothing', () => {
    start(T0)
    for (let second = 1; second <= 200; second++) {
      vi.setSystemTime(Date.now() - 4)
      vi.advanceTimersByTime(1004)
    }
    expect(seconds).toEqual(Array.from({ length: 200 }, (_, i) => i + 1))
  })
  test('after a sleep it goes on with the second of now', () => {
    start(T0)
    vi.advanceTimersByTime(1000)
    vi.setSystemTime(T0 + 60_000)
    vi.advanceTimersByTime(2000)
    expect(seconds).toEqual([1, 61, 62])
  })
  test('no timer is left after the stop, also when a frame stops it', () => {
    start(T0)
    vi.advanceTimersByTime(2000)
    stop()
    expect(vi.getTimerCount()).toBe(0)

    const onFrame = vi.fn(() => stopFromFrame())
    const stopFromFrame = sampleSource.start(onFrame)
    vi.advanceTimersByTime(3000)
    expect(onFrame).toHaveBeenCalledTimes(1)
    expect(vi.getTimerCount()).toBe(0)
  })
})
