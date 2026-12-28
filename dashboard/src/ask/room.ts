// The part of the device state that goes to the assistant, field by field. A field that is not
// written here does not leave the page. See contract.ts for what may never be added.

import type { DeviceState } from '../device/reduce.ts'
import { acView, deviceOnline, readings, telemetryFreshness, type Reading } from '../device/selectors.ts'
import { coolingView, type CoolingView } from '../forecast/view.ts'
import type { Room } from './contract.ts'

const oneDecimal = (value: number) => Math.round(value * 10) / 10

/** A number outside its limits is not a number: the server would refuse the whole question. */
function within(reading: Reading, lowest: number, highest: number, round: (value: number) => number): number | null {
  return reading.kind === 'value' && reading.value >= lowest && reading.value <= highest ? round(reading.value) : null
}

function forecastOf(view: CoolingView | null): Extract<Room, { data: 'live' }>['forecast'] {
  if (view === null) return { kind: 'none' }
  if (view.kind !== 'forecast') return { kind: view.kind }
  const { temperatureC, lowC, highC } = view
  return { kind: 'forecast', temperatureC: oneDecimal(temperatureC), lowC: oneDecimal(lowC), highC: oneDecimal(highC) }
}

export function roomOf(device: DeviceState, now: number, connected: boolean): Room {
  if (deviceOnline(device) === false) return { data: 'offline' }
  const freshness = telemetryFreshness(device, now, connected)
  if (freshness !== 'live') return { data: freshness === 'waiting' ? 'waiting' : 'old' }

  const { temperature, humidity } = readings(device)
  const ac = acView(device)
  return {
    data: 'live',
    temperatureC: within(temperature, -20, 70, oneDecimal),
    humidityPct: within(humidity, 0, 100, Math.round),
    ac:
      ac.kind === 'known'
        ? { power: ac.power, confirmed: ac.confirmed }
        : { power: 'unknown', confirmed: false },
    forecast: forecastOf(coolingView(device, now, connected)),
  }
}
