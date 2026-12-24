import type { SentMessage } from '../connection/transport.ts'
import { buildRadarLive, newCommandId } from '../contract/outgoing.ts'
import { ANSWER_MS } from '../device/control.ts'

/** The device sends for 60 s after a request, so one lost request makes no gap. */
const RENEW_MS = 30_000
const MIN_GAP_MS = 5_000

export interface RadarRequestOptions {
  now: () => number
  /** `null`: nothing was sent. */
  publish: (payload: string) => SentMessage | null
  onRefused: () => void
}

/** Keeps the live radar data running. It knows when to ask, and the session knows whether it may. */
export function createRadarRequests({ now, publish, onRefused }: RadarRequestOptions) {
  let possible = false
  let lastAt: number | null = null
  let lastId: string | null = null
  const unanswered = new Set<string>()
  let nextTimer: ReturnType<typeof setTimeout> | undefined
  let answerTimer: ReturnType<typeof setTimeout> | undefined
  let waiting: SentMessage | null = null

  const settle = () => {
    clearTimeout(answerTimer)
    waiting = null
  }
  const withdraw = () => {
    waiting?.withdraw()
    settle()
  }

  const ask = () => {
    withdraw()
    const id = newCommandId()
    const sent = publish(buildRadarLive(id))
    nextTimer = setTimeout(ask, sent === null ? MIN_GAP_MS : RENEW_MS)
    if (sent === null) return
    lastAt = now()
    lastId = id
    unanswered.add(id)
    waiting = sent
    answerTimer = setTimeout(withdraw, ANSWER_MS)
  }

  const restMs = () => {
    if (lastAt === null) return 0
    // The clock was set back: count from now, or this would wait until the clock is there again.
    lastAt = Math.min(lastAt, now())
    return lastAt + MIN_GAP_MS - now()
  }

  return {
    /** Asks as soon as it is possible, and then again and again until it is not. */
    follow(next: boolean) {
      if (next === possible) return
      possible = next
      clearTimeout(nextTimer)
      if (!next) return withdraw()
      const rest = restMs()
      if (rest > 0) nextTimer = setTimeout(ask, rest)
      else ask()
    },

    /** False: this is the answer to something else. */
    answer(id: string, ok: boolean): boolean {
      if (!unanswered.delete(id)) return false
      if (id !== lastId) return true
      settle()
      if (!ok) onRefused()
      return true
    },
  }
}
