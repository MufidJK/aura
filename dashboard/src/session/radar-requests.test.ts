import { afterEach, beforeEach, describe, expect, test, vi } from 'vitest'
import { createRadarRequests } from './radar-requests.ts'

interface Sent {
  at: number
  id: string
  withdrawn: boolean
}
let now: number
let clock: number // the time that the timers see: it never jumps
let sent: Sent[]
let writable: boolean
let refusals: number
let requests: ReturnType<typeof createRadarRequests>

beforeEach(() => {
  vi.useFakeTimers()
  now = 1_000_000
  clock = 0
  sent = []
  writable = true
  refusals = 0
  requests = createRadarRequests({
    now: () => now,
    publish: (payload) => {
      if (!writable) return null
      const message = { at: clock, id: JSON.parse(payload).id, withdrawn: false }
      sent.push(message)
      return { withdraw: () => void (message.withdrawn = true) }
    },
    onRefused: () => void refusals++,
  })
})
afterEach(() => {
  requests.follow(false)
  expect(vi.getTimerCount()).toBe(0)
  vi.useRealTimers()
})
/** In small steps, so that `clock` and `now` are right when a timer fires. */
const pass = (ms: number) => {
  for (let step = 0; step < ms; step += 100) {
    now += 100
    clock += 100
    vi.advanceTimersByTime(100)
  }
}
const times = () => sent.map(({ at }) => at)
const answerAll = () => {
  for (const { id } of sent) requests.answer(id, true)
}

describe('when it asks', () => {
  test('at once, and then every 30 s, each time with a new id', () => {
    requests.follow(true)
    expect(times()).toEqual([0])
    pass(60_000)
    expect(times()).toEqual([0, 30_000, 60_000])
    expect(new Set(sent.map(({ id }) => id)).size).toBe(3)
  })
  test('hearing the same again changes nothing', () => {
    for (let second = 0; second < 40; second++) {
      requests.follow(true)
      pass(1000)
    }
    expect(times()).toEqual([0, 30_000])
  })
  test('not while it is not possible', () => {
    requests.follow(false)
    pass(60_000)
    expect(sent).toEqual([])
    requests.follow(true)
    requests.follow(false)
    pass(60_000)
    expect(sent).toHaveLength(1)
  })
  test('again at once when it is possible again, but never twice in 5 s', () => {
    requests.follow(true)
    pass(6000)
    requests.follow(false)
    requests.follow(true)
    expect(times()).toEqual([0, 6000])
    pass(1000)
    requests.follow(false)
    pass(1000)
    requests.follow(true)
    pass(2900)
    expect(sent).toHaveLength(2)
    pass(100)
    expect(times()).toEqual([0, 6000, 11_000])
    pass(30_000)
    expect(times()).toEqual([0, 6000, 11_000, 41_000])
  })
  test('nothing was sent: again after 5 s, as long as it is possible', () => {
    writable = false
    requests.follow(true)
    pass(4000)
    writable = true
    pass(900)
    expect(sent).toEqual([])
    pass(100)
    expect(times()).toEqual([5000])
  })
  test('what was not sent does not count for the 5 s', () => {
    writable = false
    requests.follow(true)
    requests.follow(false)
    writable = true
    requests.follow(true)
    expect(times()).toEqual([0])
  })
  test('a clock that is set back never makes it wait longer', () => {
    requests.follow(true)
    now -= 3_600_000
    pass(30_000)
    expect(times()).toEqual([0, 30_000])
    now -= 3_600_000
    requests.follow(false)
    requests.follow(true)
    pass(3000)
    // The hour is not waited for, and the 5 s do not start again.
    requests.follow(false)
    requests.follow(true)
    pass(2000)
    expect(times()).toEqual([0, 30_000, 35_000])
  })
})

describe('the answer', () => {
  test('knows its own requests only', () => {
    requests.follow(true)
    expect(requests.answer('c-other', false)).toBe(false)
    expect(requests.answer(sent[0]!.id, true)).toBe(true)
    expect(refusals).toBe(0)
  })
  test('without one, the message is withdrawn after 10 s, and the next one still goes out', () => {
    requests.follow(true)
    pass(9900)
    expect(sent[0]!.withdrawn).toBe(false)
    pass(100)
    expect(sent[0]!.withdrawn).toBe(true)
    pass(20_000)
    expect(times()).toEqual([0, 30_000])
  })
  test('with one, nothing is withdrawn', () => {
    requests.follow(true)
    answerAll()
    pass(29_000)
    expect(sent[0]!.withdrawn).toBe(false)
  })
  test('a request that still waits is withdrawn when it is no longer possible', () => {
    requests.follow(true)
    requests.follow(false)
    expect(sent[0]!.withdrawn).toBe(true)
    expect(vi.getTimerCount()).toBe(0)
  })
  test('a refusal counts, also a late one', () => {
    requests.follow(true)
    pass(15_000)
    expect(requests.answer(sent[0]!.id, false)).toBe(true)
    expect(refusals).toBe(1)
  })
  test('the answer to an older request is ours, but its refusal is old news', () => {
    requests.follow(true)
    pass(30_000)
    expect(requests.answer(sent[0]!.id, false)).toBe(true)
    expect(refusals).toBe(0)
    expect(requests.answer(sent[1]!.id, false)).toBe(true)
    expect(refusals).toBe(1)
  })
})
