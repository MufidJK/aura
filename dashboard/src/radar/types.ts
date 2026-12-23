/** The LD2410C divides the distance into zones 0 to 8. */
export const ZONES = 9
export const ZONE_CM = 75
/** The page shows the last 2 minutes. */
export const WINDOW_MS = 120_000

/** What the radar sees in one second. */
export interface RadarFrame {
  at: number // milliseconds
  distanceCm: number | null // null: nothing is detected
  moving: boolean
  still: boolean
  moveEnergy: readonly number[] // 0 to 100, one for each zone
  stillEnergy: readonly number[]
  lux: number | null
}

export interface RadarLimits {
  move: readonly number[]
  still: readonly number[] // 0: this zone is not used
}

/** Where the frames come from. Today the sample, later the device. */
export interface RadarSource {
  limits: RadarLimits
  /** The frames of the 2 minutes up to `now`, oldest first. Can be empty. */
  past(now: number): RadarFrame[]
  /** One frame per second until the returned function is called. */
  start(onFrame: (frame: RadarFrame) => void): () => void
}

/** Moving and still together count as moving. */
export type RadarKind = 'still' | 'moving' | 'empty'

/** A zone in which something is detected. */
export interface ZoneHit {
  zone: number
  energy: number
  limit: number
}

export interface RadarLogLine {
  at: number
  kind: RadarKind
  distanceCm: number | null
  move: readonly ZoneHit[]
  still: readonly ZoneHit[]
}

/** One moment in a time chart. null: there was no value. */
export interface TimePoint {
  at: number
  value: number | null
}
