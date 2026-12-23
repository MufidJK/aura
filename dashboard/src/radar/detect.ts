import type { ZoneHit } from './types.ts'

/** The one rule for "something is in this zone". Limit 0 means that the radar does not use the zone. */
export function isDetected(energy: number, limit: number): boolean {
  return limit > 0 && energy >= limit
}

export function detectedZones(energy: readonly number[], limits: readonly number[]): ZoneHit[] {
  return limits
    .map((limit, zone) => ({ zone, energy: energy[zone] ?? 0, limit }))
    .filter((hit) => isDetected(hit.energy, hit.limit))
}
