import type { CurrentConfig } from './messages.ts'

/** The messages that the dashboard sends (SCHEMA v0.5, section 4). Only this file makes them. */

export type Power = 'on' | 'off'
/** The three settings that this version of the device applies. */
export type Settings = Pick<CurrentConfig, 'empty_off' | 'empty_timeout_s' | 'quiet_mode'>

export const MAX_OUTGOING_BYTES = 512
export const EMPTY_TIMEOUT_MIN_S = 300
export const EMPTY_TIMEOUT_MAX_S = 7200

export function isTimeoutAllowed(seconds: number): boolean {
  return Number.isInteger(seconds) && seconds >= EMPTY_TIMEOUT_MIN_S && seconds <= EMPTY_TIMEOUT_MAX_S
}

/** Random, so that the answer to another member is never taken for ours. */
export function newCommandId(): string {
  // Not crypto.randomUUID: browsers leave it out on http://<ip>.
  const bytes = crypto.getRandomValues(new Uint8Array(8))
  return `c-${Array.from(bytes, (byte) => byte.toString(16).padStart(2, '0')).join('')}`
}

/** `mode`, `setpoint_c`, or `fan`, even as null, would make the device refuse the command. */
export function buildAcSet(id: string, power: Power): string {
  return JSON.stringify({ v: 1, id, type: 'ac_set', power })
}

/** Live radar data for 60 s from now. It never touches the AC. */
export function buildRadarLive(id: string): string {
  return JSON.stringify({ v: 1, id, type: 'radar_live' })
}

/** `proof` shows that the sender knows the update password: see src/update/proof.ts. */
export function buildOtaStart(id: string, version: string, proof: string): string {
  return JSON.stringify({ v: 1, id, type: 'ota_start', version, proof })
}

/** Always all three settings: the device keeps nothing, and the broker keeps only the last message. */
export function buildConfig({ empty_off, empty_timeout_s, quiet_mode }: Settings): string {
  if (!isTimeoutAllowed(empty_timeout_s)) throw new Error('The device refuses this timeout')
  return JSON.stringify({ v: 1, empty_off, empty_timeout_s, quiet_mode })
}
