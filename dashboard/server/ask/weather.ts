// The weather outside from Open-Meteo (CC BY 4.0, named on the page). Only numbers and one of our
// own words leave this file, so no text of the service reaches a model.

import type { Condition, Weather } from '../../src/ask/contract.ts'
import { z } from '../../src/zod.ts'
import type { Settings } from './settings.ts'

export const WEATHER_URL = 'https://api.open-meteo.com/v1/forecast'
export const WEATHER_TIMEOUT_MS = 1500
export const WEATHER_KEPT_MS = 10 * 60_000

const answerSchema = z.object({
  current: z.object({
    temperature_2m: z.number().min(-20).max(70),
    relative_humidity_2m: z.number().min(0).max(100),
    precipitation: z.number().min(0).max(1000),
    weather_code: z.number().int(),
  }),
})

/** WMO weather codes, as Open-Meteo lists them. */
const CODES: Record<Exclude<Condition, 'unknown'>, readonly number[]> = {
  clear: [0, 1],
  partly_cloudy: [2],
  cloudy: [3],
  fog: [45, 48],
  drizzle: [51, 53, 55, 56, 57],
  rain: [61, 63, 66, 80, 81],
  heavy_rain: [65, 67, 82],
  snow: [71, 73, 75, 77, 85, 86],
  storm: [95, 96, 97, 99],
}

export const conditionOf = (code: number): Condition =>
  (Object.keys(CODES) as (keyof typeof CODES)[]).find((condition) => CODES[condition].includes(code)) ?? 'unknown'

/** null: the weather is unknown. */
export function createWeather(place: Settings['place'], fetcher: typeof fetch, now: () => number) {
  let kept: { at: number; weather: Weather } | null = null

  async function ask(latitude: number, longitude: number, signal: AbortSignal): Promise<Weather> {
    const url = new URL(WEATHER_URL)
    url.searchParams.set('latitude', latitude.toFixed(1))
    url.searchParams.set('longitude', longitude.toFixed(1))
    url.searchParams.set('current', 'temperature_2m,relative_humidity_2m,precipitation,weather_code')
    const response = await fetcher(url, { signal })
    if (!response.ok) throw new Error('No weather')
    const { current } = answerSchema.parse(await response.json())
    return {
      temperatureC: Math.round(current.temperature_2m),
      humidityPct: Math.round(current.relative_humidity_2m),
      precipitationMm: Math.round(current.precipitation * 10) / 10,
      condition: conditionOf(current.weather_code),
    }
  }

  return async function currentWeather(): Promise<Weather | null> {
    if (place === null) return null
    if (kept !== null && now() - kept.at < WEATHER_KEPT_MS) return kept.weather
    const controller = new AbortController()
    let timer: ReturnType<typeof setTimeout> | undefined
    const late = new Promise<null>((resolve) => {
      timer = setTimeout(() => {
        controller.abort()
        resolve(null)
      }, WEATHER_TIMEOUT_MS)
    })
    try {
      const weather = await Promise.race([ask(place.latitude, place.longitude, controller.signal).catch(() => null), late])
      if (weather !== null) kept = { at: now(), weather }
      return weather
    } finally {
      clearTimeout(timer)
    }
  }
}
