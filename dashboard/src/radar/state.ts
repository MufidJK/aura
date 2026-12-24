import type { RadarFrame } from './types.ts'

/** The device sends once per second. A frame this old is not "now" any more. */
export const OLD_MS = 5_000
/** `radar/setup` comes with the connection. After this long, the firmware does not know it. */
export const SETUP_MS = 5_000

export type RadarState = 'unreachable' | 'old_firmware' | 'waiting' | 'radar_error' | 'no_energies' | 'live'

export interface RadarSituation {
  connected: boolean
  /** null: not known yet. */
  online: boolean | null
  refused: boolean
  /** The device is online for `SETUP_MS` and has sent no `radar/setup`. */
  setupMissing: boolean
  frame: RadarFrame | undefined
  /** The frame is younger than `OLD_MS`. */
  fresh: boolean
}

/** Why there are no complete live numbers. The first reason that fits. */
export function radarState({ connected, online, refused, setupMissing, frame, fresh }: RadarSituation): RadarState {
  if (!connected || online === false) return 'unreachable'
  if (refused || (online && setupMissing)) return 'old_firmware'
  if (frame === undefined || !fresh) return 'waiting'
  if (!frame.ok) return 'radar_error'
  return frame.moveEnergy === null || frame.stillEnergy === null ? 'no_energies' : 'live'
}
