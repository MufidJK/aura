import { describe, expect, test } from 'vitest'
import { addFrame, addPast, emptyHistory, type RadarHistory } from './history.ts'
import type { RadarFrame, RadarKind, RadarLimits } from './types.ts'

const T0 = 1798790400_000
const limits: RadarLimits = { move: [50, 30, 15], still: [0, 40, 20] }
const SEEN: Record<RadarKind | 'both' | 'error', Partial<RadarFrame>> = {
  empty: {},
  error: { ok: false, moveEnergy: null, stillEnergy: null },
  moving: { distanceCm: 441, moving: true, moveEnergy: [9, 38, 86] },
  still: { distanceCm: 190, still: true, stillEnergy: [0, 39, 48] },
  both: { distanceCm: 300, moving: true, still: true, moveEnergy: [9, 9, 86], stillEnergy: [0, 45, 48] },
}
const frame = (second: number, seen: keyof typeof SEEN): RadarFrame => ({
  at: T0 + second * 1000,
  ok: true,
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
  test('the last one that came is the newest, also in the same millisecond or after a small step back', () => {
    const history = live(emptyHistory, [0, 'empty'], [5, 'empty'])
    for (const add of [addFrame, addPast]) {
      for (const second of [5, 4.5, 4]) {
        const after = add(history, frame(second, 'moving'), limits)
        const moved = { ...frame(5, 'moving'), at: T0 + 5001 }
        expect(after.frames).toEqual([...history.frames, moved])
        // The time is the key of a line, so two lines never have the same one.
        expect(after.log[0]).toMatchObject({ at: T0 + 5001, kind: 'moving' })
        expect(after.seconds.empty).toBeCloseTo(0, 1)
      }
    }
  })
  test('a clock that was set back by more than 1 s starts again, and the counters go on', () => {
    const before = live(emptyHistory, [0, 'still'], [1, 'still'], [3600, 'still'], [3601, 'still'])
    for (const add of [addFrame, addPast]) {
      const after = add(before, frame(10, 'still'), limits)
      expect(after.frames).toEqual([frame(10, 'still')])
      expect(after.seconds).toEqual(before.seconds)
      expect(live(after, [11, 'still']).seconds.still).toBe(3)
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
  test('up to 3 s are counted as they are, a longer gap counts nothing', () => {
    expect(live(emptyHistory, [0, 'still'], [3, 'still']).seconds.still).toBe(3)
    expect(live(emptyHistory, [0, 'still'], [3.001, 'still']).seconds.still).toBe(0)
    expect(live(emptyHistory, [0, 'still'], [600, 'still'], [601, 'still']).seconds.still).toBe(1)
  })
  test('an error is not "empty", and the steps to it and from it count nothing', () => {
    const history = live(emptyHistory, [0, 'still'], [1, 'still'], [2, 'error'], [3, 'error'], [4, 'still'], [5, 'still'])
    expect(history.seconds).toEqual({ still: 2, moving: 0, empty: 0 })
    expect(history.frames).toHaveLength(6)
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
  test('an error gives no line, and the same kind after it gives no second one', () => {
    const history = live(emptyHistory, [0, 'error'], [1, 'still'], [2, 'error'], [3, 'still'])
    expect(history.log.map(({ at }) => at)).toEqual([T0 + 1000])
    expect(live(history, [4, 'error'], [5, 'empty']).log.map(({ kind }) => kind)).toEqual(['empty', 'still'])
  })
  test('without limits a line has no zones', () => {
    const [line] = addFrame(emptyHistory, frame(0, 'both'), null).log
    expect(line).toEqual({ at: T0, kind: 'moving', distanceCm: 300, move: [], still: [] })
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
