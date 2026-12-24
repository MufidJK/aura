import { useEffect, useState } from 'react'
import { addFrame, addPast, emptyHistory, type RadarHistory } from './radar/history.ts'
import type { RadarSource } from './radar/types.ts'

const historyBefore = (source: RadarSource, now: number): RadarHistory =>
  source.past(now).reduce((history, frame) => addPast(history, frame, source.limits), emptyHistory)

/** Reads the source while the page is open, also during a pause. Each visit starts again. */
export function useRadar(source: RadarSource): RadarHistory {
  const [history, setHistory] = useState(() => historyBefore(source, Date.now()))
  useEffect(
    () => source.start((frame) => setHistory((before) => addFrame(before, frame, source.limits))),
    [source],
  )
  return history
}
