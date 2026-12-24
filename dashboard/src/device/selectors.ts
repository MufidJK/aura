import type { AcSource, StateMessage } from '../contract/messages.ts'
import { shownTime, type ChangeTime, type DeviceState } from './reduce.ts'

/** Six telemetry messages: the device sends one every 15 s. */
export const FRESH_MS = 90_000
// The screen's clock ticks once per second, so a message can be a little "from the future".
const CLOCK_TOLERANCE_MS = 5_000

export type Freshness = 'waiting' | 'live' | 'stale'
export type Reading = { kind: 'waiting' } | { kind: 'error' } | { kind: 'value'; value: number }

export interface Readings {
  temperature: Reading
  humidity: Reading
  light: Reading
  /** null: no outlet probe has been seen working, so it is left out. */
  outlet: Reading | null
}

export type PresenceView =
  | { kind: 'waiting' }
  | { kind: 'unknown' | 'leaving' | 'empty'; radarOk: boolean }
  | {
      kind: 'occupied'
      radarOk: boolean
      movement: 'moving' | 'still' | null
      distanceCm: number | null
    }

export type AcView =
  | { kind: 'waiting' }
  | {
      kind: 'known'
      power: StateMessage['ac']['power']
      source: AcSource | null
      confirmed: boolean
      changed: ChangeTime | null
    }

export function deviceOnline(state: DeviceState): boolean | null {
  return state.status?.online ?? null
}

export function telemetryFreshness(state: DeviceState, now: number, connected: boolean): Freshness {
  if (state.telemetry === null) return 'waiting'
  if (!connected || deviceOnline(state) === false) return 'stale'
  const age = now - state.telemetry.receivedAt
  return age <= FRESH_MS && age >= -CLOCK_TOLERANCE_MS ? 'live' : 'stale'
}

export function lastDataAt(state: DeviceState): number | null {
  if (state.telemetry === null) return null
  return shownTime(state.telemetry.body.ts, state.telemetry.receivedAt)
}

function reading(value: number | null, ok: boolean): Reading {
  return ok && value !== null ? { kind: 'value', value } : { kind: 'error' }
}

export function readings(state: DeviceState): Readings {
  const waiting: Reading = { kind: 'waiting' }
  if (state.telemetry === null) {
    return { temperature: waiting, humidity: waiting, light: waiting, outlet: null }
  }
  const { body } = state.telemetry
  return {
    temperature: reading(body.temp_c, body.temp_ok),
    humidity: reading(body.humidity_pct, body.temp_ok),
    light: reading(body.lux, body.lux_ok),
    outlet: state.outletSeen ? reading(body.outlet_temp_c, body.outlet_ok) : null,
  }
}

/** `lost`: our connection to the broker is gone. An old "somebody is there" would be a guess. */
export function presenceView(state: DeviceState, lost: boolean): PresenceView {
  if (lost || deviceOnline(state) === false) return { kind: 'unknown', radarOk: true }
  if (state.telemetry === null) return { kind: 'waiting' }
  const { presence, radar } = state.telemetry.body
  if (presence !== 'occupied') {
    // Without a working radar, "nobody is there" is a guess.
    return { kind: radar.ok ? presence : 'unknown', radarOk: radar.ok }
  }

  const none = { kind: presence, radarOk: radar.ok, movement: null, distanceCm: null }
  if (!radar.ok) return none
  switch (radar.target) {
    case 'moving':
    case 'both':
      return { ...none, movement: 'moving', distanceCm: radar.moving_cm }
    case 'still':
      return { ...none, movement: 'still', distanceCm: radar.still_cm }
    case 'none':
    case null:
      return none
  }
}

export function acView(state: DeviceState): AcView {
  if (state.ac === null) return { kind: 'waiting' }
  const { power, source, confirmed } = state.ac.body.ac
  return { kind: 'known', power, source, confirmed, changed: state.ac.changed }
}

/** For display only. The device decides when the AC may be turned on. */
export function compressorWaitSeconds(state: DeviceState, now: number): number {
  if (state.ac === null) return 0
  const { body, receivedAt, retained } = state.ac
  const sinceArrival = now - receivedAt
  const sinceSent = retained && body.ts !== null ? now - body.ts * 1000 : 0
  const elapsed = Math.max(0, sinceArrival, sinceSent)
  return Math.max(0, Math.ceil(body.compressor_wait_s - elapsed / 1000))
}
