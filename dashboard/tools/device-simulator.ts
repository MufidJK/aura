import type { StateMessage, TelemetryMessage } from '../src/contract/messages.ts'

export interface Outgoing {
  topic: string
  body: object
  retain: boolean
  qos: 0 | 1
}

type Presence = TelemetryMessage['presence']
type Movement = 'moving' | 'still'

const COMPRESSOR_REST_MS = 180_000
const STATE_INTERVAL_MS = 5_000
const MAX_DISTANCE_CM = 600

/** Moves a value a little, and keeps it inside its range. */
class Drift {
  value: number
  private readonly step: number
  private readonly min: number
  private readonly max: number
  constructor(value: number, step: number, min: number, max: number) {
    this.value = value
    this.step = step
    this.min = min
    this.max = max
  }
  next(random: number): number {
    const moved = this.value + (random * 2 - 1) * this.step
    this.value = Math.min(this.max, Math.max(this.min, moved))
    return Math.round(this.value * 10) / 10
  }
}

/** The device side of SCHEMA v0.2, without a network and without its own clock. */
export class DeviceSimulator {
  private readonly deviceId: string
  private readonly random: () => number
  private readonly temperature = new Drift(29.5, 0.1, 22, 34)
  private readonly humidity = new Drift(78, 0.5, 45, 90)
  private readonly light = new Drift(120, 4, 0, 400)
  private presence: Presence = 'occupied'
  private movement: Movement = 'still'
  private distanceCm = 180
  private sensorOk = true
  private booted = false
  private power: StateMessage['ac']['power'] = 'unknown'
  private source: StateMessage['ac']['source'] = null
  /** Start of the compressor rest: the last OFF, or the boot. */
  private restSince: number | null = null
  private lastWait = 0
  private stateSentAt = 0

  constructor(deviceId: string, random: () => number = Math.random) {
    this.deviceId = deviceId
    this.random = random
  }

  private message(kind: string, body: object, retain: boolean, qos: 0 | 1 = 1): Outgoing {
    return { topic: `aura/${this.deviceId}/${kind}`, body: { v: 1, ...body }, retain, qos }
  }

  private event(type: string, detail: object, now: number): Outgoing {
    return this.message('event', { ts: seconds(now), type, detail }, false)
  }

  private waitSeconds(now: number): number {
    if (this.restSince === null) return 0
    return Math.max(0, Math.ceil((this.restSince + COMPRESSOR_REST_MS - now) / 1000))
  }

  will(): Outgoing {
    return this.message('status', { online: false }, true)
  }

  connect(now: number): Outgoing[] {
    const firstTime = !this.booted
    if (firstTime) {
      this.booted = true
      this.restSince = now
    }
    const messages = [
      this.message('status', { online: true, fw: '0.0.0-sim', ts: seconds(now) }, true),
      this.state(now),
      this.message(
        'config/current',
        { empty_off: true, empty_timeout_s: 900, quiet_mode: false, ignored: [] },
        true,
      ),
    ]
    if (firstTime) messages.push(this.event('boot', { reset_reason: 'power_on' }, now))
    return messages
  }

  state(now: number): Outgoing {
    this.lastWait = this.waitSeconds(now)
    this.stateSentAt = now
    const ac = {
      power: this.power,
      mode: null,
      setpoint_c: null,
      fan: null,
      source: this.source,
      confirmed: false,
    }
    return this.message(
      'state',
      {
        ts: seconds(now),
        ac,
        compressor_wait_s: this.lastWait,
        automation: { empty_off: true, empty_timeout_s: 900 },
        quiet_mode: false,
      },
      true,
    )
  }

  telemetry(now: number): Outgoing {
    const temperature = this.temperature.next(this.random())
    const humidity = Math.round(this.humidity.next(this.random()))
    const target = this.presence === 'occupied' ? this.movement : 'none'
    return this.message(
      'telemetry',
      {
        ts: seconds(now),
        temp_c: this.sensorOk ? temperature : null,
        humidity_pct: this.sensorOk ? humidity : null,
        temp_sensor: 'dht22',
        temp_ok: this.sensorOk,
        lux: Math.round(this.light.next(this.random())),
        lux_ok: true,
        outlet_temp_c: null,
        outlet_ok: false,
        presence: this.presence,
        radar: {
          target,
          moving_cm: target === 'moving' ? this.distanceCm : null,
          still_cm: target === 'still' ? this.distanceCm : null,
          ok: true,
        },
      },
      false,
      0,
    )
  }

  /** Call it every second: it repeats `state` during the compressor rest. */
  tick(now: number): Outgoing[] {
    if (this.lastWait === 0) return []
    const over = this.waitSeconds(now) === 0
    return over || now - this.stateSentAt >= STATE_INTERVAL_MS ? [this.state(now)] : []
  }

  /** The button on the device. An ON during the compressor rest does nothing. */
  pressAcButton(power: 'on' | 'off', now: number): { messages: Outgoing[]; waitSeconds: number } {
    const wait = this.waitSeconds(now)
    if (power === 'on' && wait > 0) return { messages: [], waitSeconds: wait }
    this.power = power
    this.source = 'button'
    this.restSince = power === 'off' ? now : null
    return { messages: [this.state(now)], waitSeconds: this.lastWait }
  }

  setPresence(presence: Presence): void {
    this.presence = presence
  }

  setMovement(movement: Movement): void {
    this.movement = movement
  }

  changeDistance(centimetres: number): void {
    this.distanceCm = Math.min(MAX_DISTANCE_CM, Math.max(0, this.distanceCm + centimetres))
  }

  toggleSensorError(now: number): Outgoing[] {
    this.sensorOk = !this.sensorOk
    return [this.event(this.sensorOk ? 'sensor_ok' : 'sensor_error', { sensor: 'room' }, now)]
  }
}

function seconds(milliseconds: number): number {
  return Math.floor(milliseconds / 1000)
}
