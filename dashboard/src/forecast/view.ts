// What the Kamar page says about the cooling forecast (PRD FR-21), and when it says nothing.
import type { Cooling } from '../contract/messages.ts'
import type { DeviceState } from '../device/reduce.ts'
import { readings, telemetryFreshness } from '../device/selectors.ts'
import { forecastAhead, type EarlierSession } from './forecast.ts'

const AHEAD_MIN = 30
export const SESSIONS_TO_LEARN = 3
export const FIRST_MINUTE = 10

export type CoolingView =
  /** A new room: the average of other homes was too weak in the exam to show it. */
  | { kind: 'learning'; sessions: number }
  /** The first 10 minutes, when a number follows. */
  | { kind: 'early' }
  | { kind: 'forecast'; temperatureC: number; lowC: number; highC: number }

/** null: there is nothing to say, so the page does not mention the forecast. */
export function coolingView(device: DeviceState, now: number, connected: boolean): CoolingView | null {
  const { cooling, telemetry, ac } = device
  if (cooling === null || telemetry === null || ac?.body.ac.power !== 'on') return null
  if (telemetryFreshness(device, now, connected) !== 'live') return null

  const { sessions, on_ts: onTs } = cooling
  if (sessions.length < SESSIONS_TO_LEARN) return { kind: 'learning', sessions: sessions.length }

  // Both times are from the clock of the device: the clock of a phone can be wrong.
  const { ts } = telemetry.body
  if (onTs === null || ts === null || ts < onTs) return null
  const minutes = (ts - onTs) / 60

  const { temperature } = readings(device)
  if (temperature.kind !== 'value') return null
  // In the first minutes: the number that the page can show at minute 10.
  const from = Math.max(minutes, FIRST_MINUTE)
  const forecast = forecastAhead(AHEAD_MIN, from, temperature.value, earlierSessions(cooling))
  // Three short sessions can all end too early: a number from other homes is not shown.
  if (forecast === null || !forecast.fromRoom) return null
  if (minutes < FIRST_MINUTE) return { kind: 'early' }
  const { temperatureC, lowC, highC } = forecast
  return { kind: 'forecast', temperatureC, lowC, highC }
}

const earlierSessions = ({ sessions, step_min: step }: Cooling): EarlierSession[] =>
  sessions.map((temps) => ({ minutes: temps.map((_, index) => index * step), temps }))
