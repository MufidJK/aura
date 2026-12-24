/** The energies that the radar of the simulated device reports for each zone. */

const ZONE_CM = 75
const LAST_ZONE = 8

export const RADAR_LIMITS = {
  move: [50, 50, 40, 30, 20, 15, 15, 15, 15],
  still: [0, 0, 40, 40, 30, 30, 20, 20, 20],
}
/** The LD2410C does not measure "still" in the zones before it. */
const FIRST_STILL_ZONE = RADAR_LIMITS.still.findIndex((limit) => limit > 0)

/** A bell around the zone of the person. The noise alone, 3 to 11, stays below every limit. */
function energyIn(zone: number, center: number, peak: number, random: () => number): number {
  const bell = peak * Math.exp(-((zone - center) ** 2) / 1.4)
  return Math.min(100, Math.round(3 + random() * 8 + bell))
}

/**
 * Only the kind of `target` reaches its limits, and it is the strongest in the zone of the person.
 * `random` gives numbers from 0 to 1.
 */
export function energiesOf(target: 'moving' | 'still' | 'none', distanceCm: number, random: () => number) {
  const zone = Math.min(LAST_ZONE, Math.floor(distanceCm / ZONE_CM))
  // The place inside the zone moves the bell only a little, so that no other zone can be the strongest.
  const place = distanceCm / ZONE_CM - zone - 0.5
  const center = Math.max(target === 'still' ? FIRST_STILL_ZONE : 0, zone) + place * 0.3

  // The small peaks are a little energy near the person. With the noise they stay below 15 and 20.
  const movePeak = { moving: 82 + random() * 10, still: 3, none: 0 }[target]
  const stillPeak = { moving: 6, still: 85 + random() * 10, none: 0 }[target]
  return {
    move: RADAR_LIMITS.move.map((_, index) => energyIn(index, center, movePeak, random)),
    still: RADAR_LIMITS.still.map((limit, index) => (limit === 0 ? 0 : energyIn(index, center, stillPeak, random))),
  }
}
