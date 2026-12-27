// The cooling forecast: how warm the room will be while the AC runs. The same calculation as
// ai/cooling/src/cooling/forecast.py, which is where it was tested. forecast.json is a copy of
// the frozen file in ai/cooling: this folder is published without the rest of the repository.
// "Minutes left" is not here: the frozen rules never allow it.
import model from './forecast.json' with { type: 'json' }

export const HORIZONS_MIN = [15, 30, 60] as const
export type Horizon = (typeof HORIZONS_MIN)[number]

/** An earlier AC session of this room, from 15 minutes before the AC turned on, in time order. */
export interface EarlierSession {
  /** Minutes since that session turned on. */
  minutes: readonly number[]
  /** The temperature at each of them; null is a missing reading. */
  temps: readonly (number | null)[]
}

export interface Forecast {
  temperatureC: number
  /** The range is meant to hold the truth 8 times out of 10. It held less often in the final exam. */
  lowC: number
  highC: number
  /** How many earlier sessions of this room it is based on, at most 3. */
  earlierSessions: number
  /** False: none of them reaches that far, and the change is the average of other homes. */
  fromRoom: boolean
}

/**
 * The temperature this many minutes from now, or null when there is nothing to say.
 * `earlier`: the sessions of this room that ended before this one, oldest first.
 */
export function forecastAhead(
  horizon: Horizon,
  minutesSinceOn: number,
  tempNow: number | null,
  earlier: readonly EarlierSession[],
): Forecast | null {
  if (tempNow === null || Number.isNaN(tempNow)) return null
  if (!(minutesSinceOn >= 0 && minutesSinceOn <= model.max_minutes_since_on)) return null

  const recent = earlier.slice(-model.sessions_remembered)
  const ofRoom = roomChange(recent, minutesSinceOn, horizon)
  const change = ofRoom ?? averageChange(minutesSinceOn, horizon)
  const width = model.range.widths[horizon][recent.length === 0 ? '0' : recent.length < 3 ? '1-2' : '3+']
  const temperatureC = tempNow + change
  return {
    temperatureC,
    lowC: temperatureC - width,
    highC: temperatureC + width,
    earlierSessions: recent.length,
    fromRoom: ofRoom !== null,
  }
}

/** The average change of these sessions from the same minute, or null when none reaches that far. */
function roomChange(sessions: readonly EarlierSession[], minute: number, horizon: Horizon): number | null {
  const changes = sessions.flatMap((session) => {
    const from = temperatureAt(session, minute)
    const to = temperatureAt(session, minute + horizon)
    return from === null || to === null ? [] : [to - from]
  })
  if (changes.length === 0) return null
  const mean = changes.reduce((sum, change) => sum + change, 0) / changes.length
  // Rounded like the tested calculation.
  return Number(mean.toFixed(4))
}

/** The temperature at this minute, on a straight line between two readings that are close enough. */
function temperatureAt({ minutes, temps }: EarlierSession, minute: number): number | null {
  let before: { minute: number; temp: number } | null = null
  for (const [index, at] of minutes.entries()) {
    const temp = temps[index]
    if (temp === null || temp === undefined || Number.isNaN(temp)) continue
    if (at === minute) return temp
    if (at > minute) {
      if (before === null || at - before.minute > model.max_reading_gap_min) return null
      return before.temp + ((temp - before.temp) * (minute - before.minute)) / (at - before.minute)
    }
    before = { minute: at, temp }
  }
  return null
}

/** The average change in the homes that the forecast learned from. */
function averageChange(minute: number, horizon: Horizon): number {
  const { minutes, change_c: changes } = model.average_curve[horizon]
  const next = minutes.findIndex((at) => at >= minute)
  if (next <= 0) return changes[next === 0 ? 0 : changes.length - 1]!
  const [from, to] = [minutes[next - 1]!, minutes[next]!]
  const [start, end] = [changes[next - 1]!, changes[next]!]
  return start + ((end - start) * (minute - from)) / (to - from)
}
