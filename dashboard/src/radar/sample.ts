import { detectedZones } from './detect.ts'
import { WINDOW_MS, ZONE_CM, type RadarFrame, type RadarLimits, type RadarSource } from './types.ts'

const STORY_S = 90
const PAST_S = WINDOW_MS / 1000

const limits: RadarLimits = {
  move: [50, 50, 40, 30, 20, 15, 15, 15, 15],
  still: [0, 0, 40, 40, 30, 30, 20, 20, 20],
}

/** Gives the next number from 0 to 1. */
type Noise = () => number

/** Mulberry32. The seed is the second, so that the same second always has the same noise. */
function noiseOf(second: number): Noise {
  let state = second
  return () => {
    state = (state + 0x6d2b79f5) | 0
    let hash = Math.imul(state ^ (state >>> 15), 1 | state)
    hash = (hash + Math.imul(hash ^ (hash >>> 7), 61 | hash)) ^ hash
    return ((hash ^ (hash >>> 14)) >>> 0) / 2 ** 32
  }
}

/** A person walks in, sits, shifts once, and leaves. Then the room is empty. */
function personAt(second: number): { cm: number; walking: boolean } | null {
  if (second < 14) return { cm: 460 - (270 * second) / 14, walking: true }
  if (second < 60) return { cm: 190, walking: second >= 35 && second <= 37 }
  if (second < 70) return { cm: 190 + (330 * (second - 60)) / 10, walking: true }
  return null
}

/** A bell around the zone of the person. The noise alone stays below every limit. */
function energyIn(zone: number, cm: number | null, peak: number, noise: Noise): number {
  const bell = cm === null ? 0 : peak * Math.exp(-((zone - cm / ZONE_CM) ** 2) / 1.4)
  return Math.min(100, Math.round(3 + noise() * 8 + bell))
}

/** `sampleFrame` with the noise as an argument, so that a test can try the worst one. */
export function frameOf(at: number, noise: Noise): RadarFrame {
  const second = Math.floor(at / 1000)
  const person = personAt(second % STORY_S)
  const cm = person?.cm ?? null
  const movePeak = person?.walking ? 82 + noise() * 10 : 14
  const stillPeak = person?.walking ? 42 : 90 + noise() * 10
  const moveEnergy = limits.move.map((_, zone) => energyIn(zone, cm, movePeak, noise))
  // The LD2410C does not measure "still" in the zones without a limit.
  const stillEnergy = limits.still.map((limit, zone) => (limit === 0 ? 0 : energyIn(zone, cm, stillPeak, noise)))
  const moving = detectedZones(moveEnergy, limits.move).length > 0
  const still = detectedZones(stillEnergy, limits.still).length > 0
  return {
    at: second * 1000,
    distanceCm: cm !== null && (moving || still) ? Math.round(cm + (noise() - 0.5) * 12) : null,
    moving,
    still,
    moveEnergy,
    stillEnergy,
    lux: Math.round(120 + noise() * 5 - (cm !== null && cm < 240 ? 16 : 0)),
  }
}

export function sampleFrame(at: number): RadarFrame {
  return frameOf(at, noiseOf(Math.floor(at / 1000)))
}

/** Made up by the app. The page must say so while this is its source. */
export const sampleSource: RadarSource = {
  limits,
  past: (now) => Array.from({ length: PAST_S }, (_, i) => sampleFrame(now - (PAST_S - 1 - i) * 1000)),
  start(onFrame) {
    let timer: ReturnType<typeof setTimeout>
    // The second of the start is already the last one of `past`.
    let shown = Math.floor(Date.now() / 1000)
    const wait = () => {
      timer = setTimeout(tick, 1000 - (Date.now() % 1000))
    }
    const tick = () => {
      const now = Date.now()
      const second = Math.floor(now / 1000)
      // Before the frame, because `onFrame` may stop the source.
      wait()
      // A timer can fire a little early. Then this second was shown already, and the next one follows at once.
      if (second === shown) return
      shown = second
      onFrame(sampleFrame(now))
    }
    wait()
    return () => clearTimeout(timer)
  },
}
