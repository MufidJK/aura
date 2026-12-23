import { useEffect, useState } from 'react'
import { addFrame, addPast, emptyHistory, type RadarHistory } from './radar/history.ts'
import type { RadarFrame, RadarSource } from './radar/types.ts'

/** There is one frame per second. After more than this, some are missing. */
const MISSED_MS = 1500

const historyBefore = (source: RadarSource, now: number): RadarHistory =>
  source.past(now).reduce((history, frame) => addPast(history, frame, source.limits), emptyHistory)

/** A browser slows down a page that nobody looks at. The source may still know what the page missed. */
function follow(source: RadarSource, history: RadarHistory, frame: RadarFrame): RadarHistory {
  const last = history.frames.at(-1)
  const missed = last !== undefined && frame.at - last.at > MISSED_MS ? source.past(frame.at) : []
  return addFrame(history, frame, source.limits, missed)
}

interface Pause {
  at: number
  shown: RadarHistory
}

/** Reads the source while the page is open. Each visit starts again. */
export function useRadar(source: RadarSource) {
  const [newest, setNewest] = useState(() => historyBefore(source, Date.now()))
  const [pause, setPause] = useState<Pause | null>(null)

  // Also during a pause, so that the paused time is counted and "go on" shows the newest state.
  useEffect(
    () => source.start((frame) => setNewest((history) => follow(source, history, frame))),
    [source],
  )

  return {
    history: pause?.shown ?? newest,
    pausedAt: pause?.at ?? null,
    togglePause: () => setPause(pause === null ? { at: Date.now(), shown: newest } : null),
  }
}
