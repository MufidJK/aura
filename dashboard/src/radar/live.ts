import type { RadarLiveMessage, RadarSetup } from '../contract/messages.ts'
import { CLOCK_BACK_MS } from './history.ts'
import { WINDOW_MS, type RadarFrame, type RadarLimits } from './types.ts'

/** `at` is the arrival, because the time of the device has whole seconds and can be missing. */
export function toFrame(body: RadarLiveMessage, at: number): RadarFrame {
  const { ok, target, moving_cm, still_cm, move_energy, still_energy, lux, lux_ok } = body
  const moving = target === 'moving' || target === 'both'
  const still = target === 'still' || target === 'both'
  return {
    at,
    ok,
    distanceCm: moving ? moving_cm : still ? still_cm : null,
    moving,
    still,
    moveEnergy: move_energy,
    stillEnergy: still_energy,
    lux: lux_ok ? lux : null,
  }
}

/** The radar also reports a limit for the zones behind its farthest one, which it does not use. */
function usedLimits(limits: readonly number[], farthest: number): number[] {
  return limits.map((limit, zone) => (zone <= farthest ? limit : 0))
}

export function limitsOf(setup: RadarSetup | null): RadarLimits | null {
  if (setup === null || !setup.ok) return null
  return {
    move: usedLimits(setup.move_limits, setup.max_move_zone),
    still: usedLimits(setup.still_limits, setup.max_still_zone),
  }
}

/** After a small step back of the clock, new frames are a little ahead of it (`withFrame`). */
const AHEAD_MS = 2 * CLOCK_BACK_MS

/** The frames of the 2 minutes up to `now`. After the clock was set back, old ones are from "later". */
export function framesUntil(frames: readonly RadarFrame[], now: number): readonly RadarFrame[] {
  return frames.filter(({ at }) => now - at <= WINDOW_MS && at - now <= AHEAD_MS)
}
