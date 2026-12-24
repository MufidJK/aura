import { detectedZones } from './detect.ts'
import { MAX_GAP_MS } from './selectors.ts'
import { WINDOW_MS, type RadarFrame, type RadarKind, type RadarLimits, type RadarLogLine } from './types.ts'

/** A frame that is older than the last one by more than this means that the clock was set back. */
export const CLOCK_BACK_MS = 1_000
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

/**
 * The frames of the 2 minutes up to this one. The one that came last is always the newest: several
 * can come in the same millisecond, and the clock can go back a little. Each has its own time.
 */
export function withFrame(frames: readonly RadarFrame[], frame: RadarFrame): readonly RadarFrame[] {
  const last = frames.at(-1)
  if (last !== undefined && frame.at <= last.at) {
    return last.at - frame.at > CLOCK_BACK_MS ? [frame] : [...frames, { ...frame, at: last.at + 1 }]
  }
  return [...frames.filter((old) => frame.at - old.at <= WINDOW_MS), frame]
}

/** A frame from before the page was opened: it is shown, but its time is not counted. */
export function addPast(history: RadarHistory, frame: RadarFrame, limits: RadarLimits | null): RadarHistory {
  const frames = withFrame(history.frames, frame)
  return { ...history, frames, log: addLine(history.log, frames.at(-1)!, limits) }
}

export function addFrame(history: RadarHistory, frame: RadarFrame, limits: RadarLimits | null): RadarHistory {
  const next = addPast(history, frame, limits)
  const last = history.frames.at(-1)
  if (last === undefined) return next
  const step = frame.at - last.at
  // Nobody knows what was there during a gap or an error, so that time is not counted.
  if (step < 0 || step > MAX_GAP_MS || !last.ok || !frame.ok) return next
  const kind = kindOf(frame)
  return { ...next, seconds: { ...next.seconds, [kind]: next.seconds[kind] + step / 1000 } }
}

function addLine(
  log: readonly RadarLogLine[],
  frame: RadarFrame,
  limits: RadarLimits | null,
): readonly RadarLogLine[] {
  if (!frame.ok) return log
  const kind = kindOf(frame)
  if (log[0]?.kind === kind) return log
  const line: RadarLogLine = {
    at: frame.at,
    kind,
    distanceCm: frame.distanceCm,
    move: detectedZones(frame.moveEnergy, limits?.move ?? null),
    still: detectedZones(frame.stillEnergy, limits?.still ?? null),
  }
  return [line, ...log].slice(0, MAX_LINES)
}
