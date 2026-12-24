/** The LD2410C divides the distance into zones 0 to 8. */
export const ZONES = 9
export const ZONE_CM = 75
/** The page shows the last 2 minutes. */
export const WINDOW_MS = 120_000

/** What the radar sees in one second. */
export interface RadarFrame {
  at: number // when it arrived, in milliseconds
  ok: boolean // false: the radar gives nothing. That is not the same as an empty room.
  distanceCm: number | null // null: nothing is detected, or the radar gives nothing
  moving: boolean
  still: boolean
  moveEnergy: readonly number[] | null // 0 to 100, one for each zone. null: the radar did not say
  stillEnergy: readonly number[] | null
  lux: number | null
}

export interface RadarLimits {
  move: readonly number[]
  still: readonly number[] // 0: this zone is not used
}

/** Where the frames come from. */
export interface RadarSource {
  /** null: the radar did not say. Read it again for each frame, because it can change. */
  readonly limits: RadarLimits | null
  /** The frames that were received in the 2 minutes up to `now`, oldest first. Can be empty. */
  past(now: number): readonly RadarFrame[]
  /** "The page is open", until the returned function is called. The frames come about once per second. */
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

/** One moment in a time chart. */
export interface TimePoint {
  at: number
  /** false: the radar gave nothing in this moment, so there is no value. */
  ok: boolean
  /** null with `ok`: no distance, because nothing was detected, or the light sensor failed. */
  value: number | null
}
