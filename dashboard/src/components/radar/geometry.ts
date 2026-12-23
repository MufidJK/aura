import { WINDOW_MS, ZONES, type TimePoint } from '../../radar/types.ts'

/** The part of a chart inside its axes, in pixels of the SVG. */
export interface Plot {
  left: number
  right: number
  bottom: number
}

export const PLOT_TOP = 8
/** Room under the lowest line for the lower half of its label. */
export const BELOW_PLOT = 10

const GUTTER = 34
const DIGIT = 8.6
const FARTHEST_CM = 600
const LUX_TOPS = [200, 500, 1000, 2000, 5000, 10_000, 100_000]

const clamp = (value: number, low: number, high: number) => Math.min(Math.max(value, low), high)
const round = (pixels: number) => Math.round(pixels * 10) / 10

export const zonePlot = (width: number): Plot => ({ left: GUTTER, right: width, bottom: 148 })

/** `topLabel` is the widest label of the axis, for example "100.000". */
export const timePlot = (width: number, topLabel: string): Plot => ({
  left: Math.max(GUTTER, Math.ceil(topLabel.length * DIGIT) + 8),
  // The dot at the newest value needs its radius.
  right: width - 8,
  bottom: 112,
})

/** A value above the axis stays at the top line. */
export const yOf = (plot: Plot, value: number, top: number): number =>
  round(plot.bottom - clamp(value / top, 0, 1) * (plot.bottom - PLOT_TOP))

const zoneWidth = (plot: Plot) => (plot.right - plot.left) / ZONES

export const zoneX = (plot: Plot, zone: number): number => round(plot.left + zoneWidth(plot) * (zone + 0.5))

export const nearestZone = (plot: Plot, x: number): number =>
  clamp(Math.floor((x - plot.left) / zoneWidth(plot)), 0, ZONES - 1)

/** The right end is the newest frame, so a short history starts in the middle. */
export const timeX = (plot: Plot, at: number, newest: number): number =>
  round(plot.right - ((newest - at) / WINDOW_MS) * (plot.right - plot.left))

/** By time and not by place in the list, because frames can be missing. */
export function nearestTime(plot: Plot, points: readonly TimePoint[], x: number): number | null {
  const newest = points.at(-1)?.at
  if (newest === undefined) return null
  const wanted = newest - ((plot.right - x) / (plot.right - plot.left)) * WINDOW_MS
  return points.reduce((best, { at }) => (Math.abs(at - wanted) < Math.abs(best - wanted) ? at : best), newest)
}

export const axisTop = (unit: 'distance' | 'lux', largest: number): number =>
  unit === 'distance' ? FARTHEST_CM : (LUX_TOPS.find((top) => top >= largest) ?? LUX_TOPS.at(-1)!)

/** One piece of a line. A single point is drawn too: the round end makes it visible. */
export const linePath = (points: readonly (readonly [x: number, y: number])[]): string =>
  points.map(([x, y], index) => `${index === 0 ? 'M' : 'L'}${x} ${y}`).join('') + (points.length === 1 ? 'h0' : '')

/** The dashed line. It has a gap where the radar does not use the zone. */
export const limitPath = (plot: Plot, limits: readonly number[]): string =>
  limits
    .map((limit, zone) => {
      if (limit <= 0) return ''
      const start = zone === 0 || limits[zone - 1]! <= 0
      return `${start ? 'M' : 'L'}${zoneX(plot, zone)} ${yOf(plot, limit, 100)}`
    })
    .join('')
