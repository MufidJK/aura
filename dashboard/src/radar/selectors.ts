import type { RadarFrame, TimePoint } from './types.ts'

/** One missed frame is not a gap. After more than this, nobody knows what happened in between. */
export const MAX_GAP_MS = 3_000

/** The first one when several are equal. */
export function strongestZone(energy: readonly number[]): number {
  return energy.indexOf(Math.max(...energy))
}

export function rangeOf(points: readonly TimePoint[]): { min: number; max: number } | null {
  const values = points.map((point) => point.value).filter((value) => value !== null)
  if (values.length === 0) return null
  return { min: Math.min(...values), max: Math.max(...values) }
}

/** The points of one chart. A frame in error has no value, whatever is in it. */
export function timePoints(
  frames: readonly RadarFrame[],
  value: (frame: RadarFrame) => number | null,
): TimePoint[] {
  return frames.map((frame) => ({ at: frame.at, ok: frame.ok, value: frame.ok ? value(frame) : null }))
}

/** The parts of a line that may be drawn: nothing is drawn through a time without a value. */
export function linePieces(points: readonly TimePoint[]): { at: number; value: number }[][] {
  const pieces: { at: number; value: number }[][] = []
  let lastAt: number | null = null
  for (const { at, value } of points) {
    if (value === null) {
      lastAt = null
      continue
    }
    if (lastAt === null || at - lastAt > MAX_GAP_MS) pieces.push([])
    pieces.at(-1)?.push({ at, value })
    lastAt = at
  }
  return pieces
}
