import type { ZoneHit } from './types.ts'

/** The one rule for "something is in this zone". Limit 0 means that the radar does not use the zone. */
export function isDetected(energy: number, limit: number): boolean {
  return limit > 0 && energy >= limit
}

/** Empty when the energies or the limits are not known. */
export function detectedZones(energy: readonly number[] | null, limits: readonly number[] | null): ZoneHit[] {
  if (energy === null || limits === null) return []
  return limits
    .map((limit, zone) => ({ zone, energy: energy[zone] ?? 0, limit }))
    .filter((hit) => isDetected(hit.energy, hit.limit))
}
