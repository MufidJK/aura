import { describe, expect, test } from 'vitest'
import { addFrame, addPast, emptyHistory, type RadarHistory } from './history.ts'
import type { RadarFrame, RadarKind, RadarLimits } from './types.ts'

const T0 = 1798790400_000
const limits: RadarLimits = { move: [50, 30, 15], still: [0, 40, 20] }
const SEEN: Record<RadarKind | 'both', Partial<RadarFrame>> = {
  empty: {},
  moving: { distanceCm: 441, moving: true, moveEnergy: [9, 38, 86] },
  still: { distanceCm: 190, still: true, stillEnergy: [0, 39, 48] },
  both: { distanceCm: 300, moving: true, still: true, moveEnergy: [9, 9, 86], stillEnergy: [0, 45, 48] },
}
const frame = (second: number, seen: keyof typeof SEEN): RadarFrame => ({
  at: T0 + second * 1000,
  distanceCm: null,
  moving: false,
  still: false,
  moveEnergy: [5, 5, 5],
  stillEnergy: [0, 5, 5],
  lux: 120,
  ...SEEN[seen],
})
type Step = [second: number, seen: keyof typeof SEEN]
const past = (history: RadarHistory, ...steps: Step[]) =>
  steps.reduce((state, step) => addPast(state, frame(...step), limits), history)
const live = (history: RadarHistory, ...steps: Step[]) =>
  steps.reduce((state, step) => addFrame(state, frame(...step), limits), history)

describe('the frames', () => {
  test('the last 120 s by their time, not by their number', () => {
    const every2s = Array.from({ length: 200 }, (_, i): Step => [i * 2, 'empty'])
    const { frames } = live(emptyHistory, ...every2s)
    expect(frames).toHaveLength(61)
    expect(frames[0]?.at).toBe(T0 + 278_000)
    expect(live(emptyHistory, [0, 'empty'], [1, 'empty'], [121, 'empty']).frames.map((f) => (f.at - T0) / 1000)).toEqual([1, 121])
  })
  test('a frame that is not newer changes nothing', () => {
    const history = live(emptyHistory, [0, 'empty'], [5, 'empty'])
    for (const add of [addFrame, addPast]) {
      expect(add(history, frame(5, 'moving'), limits)).toBe(history)
      expect(add(history, frame(4, 'moving'), limits)).toBe(history)
    }
  })
})

describe('the seconds since the page was opened', () => {
  test('the past is not counted, and the first new frame counts from its last one', () => {
    const history = past(emptyHistory, [0, 'still'], [1, 'still'], [2, 'moving'])
    expect(history.seconds).toEqual({ still: 0, moving: 0, empty: 0 })
    expect(live(history, [3, 'still']).seconds).toEqual({ still: 1, moving: 0, empty: 0 })
  })
  test('without a past the first frame has nothing to count from', () => {
    expect(live(emptyHistory, [0, 'still']).seconds).toEqual({ still: 0, moving: 0, empty: 0 })
  })
  test('each kind on its own, and moving while still is moving', () => {
    const history = live(emptyHistory, [0, 'empty'], [1, 'still'], [2, 'both'], [3, 'moving'], [4.5, 'empty'])
    expect(history.seconds).toEqual({ still: 1, moving: 2, empty: 1.5 })
  })
  test('a page that slept counts 2 s at most', () => {
    expect(live(emptyHistory, [0, 'still'], [2, 'still']).seconds.still).toBe(2)
    expect(live(emptyHistory, [0, 'still'], [600, 'still']).seconds.still).toBe(2)
  })
  test('what a sleeping page missed is shown, but only 2 s are counted', () => {
    const before = live(emptyHistory, [0, 'still'], [1, 'still'])
    const missed = [frame(1, 'moving'), frame(598, 'still'), frame(599, 'moving'), frame(600, 'empty')]
    const after = addFrame(before, frame(600, 'empty'), limits, missed)
    expect(after.frames.map(({ at }) => (at - T0) / 1000)).toEqual([598, 599, 600])
    expect(after.log.map(({ kind }) => kind)).toEqual(['empty', 'moving', 'still'])
    expect(after.seconds).toEqual({ still: 1, moving: 0, empty: 2 })
  })
})

describe('the log', () => {
  test('a line only when the kind changes, newest first, also for the past', () => {
    const history = live(past(emptyHistory, [0, 'still'], [1, 'still'], [2, 'moving']), [3, 'both'], [4, 'empty'])
    expect(history.log).toEqual([
      { at: T0 + 4000, kind: 'empty', distanceCm: null, move: [], still: [] },
      { at: T0 + 2000, kind: 'moving', distanceCm: 441, move: [{ zone: 1, energy: 38, limit: 30 }, { zone: 2, energy: 86, limit: 15 }], still: [] },
      { at: T0, kind: 'still', distanceCm: 190, move: [], still: [{ zone: 2, energy: 48, limit: 20 }] },
    ])
  })
  test('has at most 4 lines', () => {
    const history = live(emptyHistory, [0, 'empty'], [1, 'still'], [2, 'empty'], [3, 'still'], [4, 'both'])
    expect(history.log.map((line) => line.kind)).toEqual(['moving', 'still', 'empty', 'still'])
    expect(history.log[0]?.still).toEqual([{ zone: 1, energy: 45, limit: 40 }, { zone: 2, energy: 48, limit: 20 }])
  })
  test('a kind that lasts longer than the frames are kept gives no second line', () => {
    const steps = Array.from({ length: 300 }, (_, i): Step => [i, 'still'])
    expect(live(emptyHistory, ...steps).log).toHaveLength(1)
  })
})

test('adding does not change the history before it', () => {
  const before = live(emptyHistory, [0, 'still'])
  const copy = structuredClone(before)
  live(before, [1, 'moving'])
  expect(before).toEqual(copy)
  expect(emptyHistory).toEqual({ frames: [], seconds: { still: 0, moving: 0, empty: 0 }, log: [] })
})
