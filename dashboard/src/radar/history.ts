import { detectedZones } from './detect.ts'
import { WINDOW_MS, type RadarFrame, type RadarKind, type RadarLimits, type RadarLogLine } from './types.ts'

/** A page that slept does not know what happened, so it counts no more than this. */
const MAX_STEP_MS = 2_000
const MAX_LINES = 4

export interface RadarHistory {
  /** Of the last 2 minutes, oldest first. */
  frames: readonly RadarFrame[]
  /** Since the page was opened. */
  seconds: Readonly<Record<RadarKind, number>>
  /** Newest first. */
  log: readonly RadarLogLine[]
}

export const emptyHistory: RadarHistory = {
  frames: [],
  seconds: { still: 0, moving: 0, empty: 0 },
  log: [],
}

function kindOf(frame: RadarFrame): RadarKind {
  if (frame.moving) return 'moving'
  return frame.still ? 'still' : 'empty'
}

/** A frame from before the page was opened: it is shown, but its time is not counted. */
export function addPast(history: RadarHistory, frame: RadarFrame, limits: RadarLimits): RadarHistory {
  const last = history.frames.at(-1)
  if (last !== undefined && frame.at <= last.at) return history
  return {
    ...history,
    frames: [...history.frames.filter((old) => frame.at - old.at <= WINDOW_MS), frame],
    log: addLine(history.log, frame, limits),
  }
}

/** `missed` are the frames since the last one, when the page slept. They are shown and not counted. */
export function addFrame(
  history: RadarHistory,
  frame: RadarFrame,
  limits: RadarLimits,
  missed: readonly RadarFrame[] = [],
): RadarHistory {
  const next = [...missed.filter(({ at }) => at < frame.at), frame].reduce(
    (state, one) => addPast(state, one, limits),
    history,
  )
  const last = history.frames.at(-1)
  if (next === history || last === undefined) return next
  const kind = kindOf(frame)
  const step = Math.min(frame.at - last.at, MAX_STEP_MS) / 1000
  return { ...next, seconds: { ...next.seconds, [kind]: next.seconds[kind] + step } }
}

function addLine(log: readonly RadarLogLine[], frame: RadarFrame, limits: RadarLimits): readonly RadarLogLine[] {
  const kind = kindOf(frame)
  if (log[0]?.kind === kind) return log
  const line: RadarLogLine = {
    at: frame.at,
    kind,
    distanceCm: frame.distanceCm,
    move: detectedZones(frame.moveEnergy, limits.move),
    still: detectedZones(frame.stillEnergy, limits.still),
  }
  return [line, ...log].slice(0, MAX_LINES)
}
