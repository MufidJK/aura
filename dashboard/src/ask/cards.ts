// The card under an answer, and the list "Data yang dipakai". The app fills both from its own live
// data and in the chosen language, never from the words of a model.

import type { DeviceState } from '../device/reduce.ts'
import { acView, presenceView, readings } from '../device/selectors.ts'
import { coolingView } from '../forecast/view.ts'
import { formatDistance, formatTemperature, formatWhole } from '../text/format.ts'
import { text } from '../text/text.ts'
import type { Card, Weather } from './contract.ts'
import { roomOf } from './room.ts'

/** What the assistant may look at: no session, no connection, nothing that can send. */
export interface Live {
  device: DeviceState
  connected: boolean
}

export interface CardView {
  kind: Exclude<Card, 'none'>
  title: string
  lines: string[]
  /** The weather names its source, because its license asks for it. */
  source?: boolean
}

export interface Fact {
  name: string
  value: string
}

const celsius = (value: number) => `${formatTemperature(value)} °C`

export const outsideText = ({ temperatureC, condition }: Weather): string =>
  `${text.ask.aboutOutside(temperatureC)}, ${text.ask.conditions[condition]}`

/** The one line on the closed row of a phone, the list, and why it has no numbers. */
export function dataUsed({ device, connected }: Live, weather: Weather | null, now: number) {
  const room = roomOf(device, now, connected)
  const words = text.ask
  const facts: Fact[] = []
  let summary: string
  let why: string | null = null

  if (room.data === 'live') {
    const temperature = room.temperatureC === null ? words.noValue : celsius(room.temperatureC)
    summary = `${temperature}, ${text.ac[room.ac.power]}`
    const forecast = room.forecast
    facts.push(
      { name: words.facts.temperature, value: temperature },
      {
        name: words.facts.humidity,
        value: room.humidityPct === null ? words.noValue : `${formatWhole(room.humidityPct)}%`,
      },
      { name: words.facts.ac, value: words.acState[room.ac.power] },
      {
        name: words.facts.forecast,
        value: forecast.kind === 'forecast' ? celsius(forecast.temperatureC) : words.forecast[forecast.kind],
      },
    )
  } else {
    summary = words.short[room.data]
    why = words.leftOut[room.data]
  }
  if (weather !== null) facts.push({ name: words.facts.outside, value: outsideText(weather) })
  return { summary, why, facts }
}

export function cardOf(card: Card, { device, connected }: Live, weather: Weather | null, now: number): CardView | null {
  const words = text.ask
  const room = roomOf(device, now, connected)
  const noData = room.data === 'live' ? null : words.leftOut[room.data]

  switch (card) {
    case 'none':
      return null

    case 'room': {
      if (room.data !== 'live') return { kind: card, title: words.short[room.data], lines: [words.leftOut[room.data]] }
      const { temperature, humidity } = readings(device)
      return {
        kind: card,
        title: temperature.kind === 'value' ? celsius(temperature.value) : text.readings.sensorError,
        lines: [
          text.readings.temperature,
          ...(humidity.kind === 'value' ? [`${text.readings.humidity} ${formatWhole(humidity.value)}%`] : []),
        ],
      }
    }

    case 'ac': {
      const ac = acView(device)
      if (ac.kind === 'waiting') return { kind: card, title: text.ac.waiting, lines: [] }
      let note: string | null = null
      if (noData !== null) note = text.ac.lastKnown
      else if (!ac.confirmed && ac.power !== 'unknown') note = text.ac.notConfirmed
      return { kind: card, title: text.ac[ac.power], lines: note === null ? [] : [note] }
    }

    case 'forecast': {
      const view = coolingView(device, now, connected)
      if (view === null) return { kind: card, title: words.noForecast, lines: noData === null ? [] : [noData] }
      if (view.kind === 'learning') {
        return { kind: card, title: text.forecast.title, lines: [text.forecast.learning(view.sessions)] }
      }
      if (view.kind === 'early') return { kind: card, title: text.forecast.title, lines: [text.forecast.early] }
      return {
        kind: card,
        title: text.forecast.about(view.temperatureC),
        lines: [text.forecast.title, text.forecast.range(view.lowC, view.highC)],
      }
    }

    // The same words as the page Kamar.
    case 'presence': {
      const presence = presenceView(device, !connected)
      const occupied = presence.kind === 'occupied' ? presence : null
      const details = [
        occupied?.movement ? text.presence[occupied.movement] : null,
        occupied?.distanceCm == null ? null : text.presence.fromDevice(formatDistance(occupied.distanceCm)),
      ].filter((part) => part !== null)
      return { kind: card, title: text.presence[presence.kind], lines: details.length > 0 ? [details.join(', ')] : [] }
    }

    case 'weather':
      if (weather === null) return { kind: card, title: words.noWeather, lines: [] }
      return {
        kind: card,
        title: outsideText(weather),
        lines: [`${words.facts.outside}, ${text.readings.humidity.toLowerCase()} ${formatWhole(weather.humidityPct)}%`],
        source: true,
      }
  }
}
