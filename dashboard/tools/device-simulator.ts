import type { Cooling, RadarSetup, Reason, StateMessage, TelemetryMessage } from '../src/contract/messages.ts'
import { isTimeoutAllowed, MAX_OUTGOING_BYTES, type Power, type Settings } from '../src/contract/outgoing.ts'
import type { CommandTopicKind } from '../src/contract/topics.ts'
import { energiesOf, RADAR_LIMITS } from './radar-energies.ts'

export interface Outgoing {
  topic: string
  /** null: an empty message, which deletes the retained one from the broker. */
  body: object | null
  retain: boolean
  qos: 0 | 1
}

type Presence = TelemetryMessage['presence']
type Movement = 'moving' | 'still'

interface Refusal {
  reason: Reason
  retryAfterS?: number
}

const DEFAULT_SETTINGS: Settings = { empty_off: true, empty_timeout_s: 900, quiet_mode: false }
/** Known fields of `config` that this version does not apply. */
const IGNORED_SETTINGS = ['screen_off_when_dark', 'schedules']
const COMPRESSOR_REST_MS = 180_000
const MIN_SEND_GAP_MS = 2_000
const STATE_INTERVAL_MS = 5_000
const MAX_DISTANCE_CM = 600
const RADAR_LIVE_MS = 60_000

// FOR TESTS ONLY. The room of the simulated device is a made-up curve, so that the recorder
// and the scoring of the cooling forecast can be tried without a device. No number here was
// measured, and a result on it proves nothing about the accuracy of the forecast.
const OUTSIDE_C = 29.5
/** With the AC on the room falls towards this, quickly first and then slowly. */
const FLOOR_C = 25
const COOLING_MS = 15 * 60_000
const WARMING_MS = 45 * 60_000

/** The rule of the firmware: a session starts after this long of known "off". */
const OFF_BEFORE_SESSION_MS = 30 * 60_000
const COOLING_STEP_MIN = 5
const COOLING_POINTS = 19

/** The made-up room, so many minutes after the AC turned on in a warm room. */
const cooledFor = (minutes: number) =>
  FLOOR_C + (OUTSIDE_C - FLOOR_C) * Math.exp((-minutes * 60_000) / COOLING_MS)
const oneDecimal = (value: number) => Math.round(value * 10) / 10
const MADE_UP_SESSION = Array.from({ length: COOLING_POINTS }, (_, i) => oneDecimal(cooledFor(i * COOLING_STEP_MIN)))

const RADAR_SETUP: RadarSetup = {
  v: 1,
  ok: true,
  max_move_zone: 8,
  max_still_zone: 8,
  move_limits: [...RADAR_LIMITS.move],
  still_limits: [...RADAR_LIMITS.still],
  unoccupied_s: 5,
}
/** The radar did not answer when the device started. */
const RADAR_SETUP_UNKNOWN: RadarSetup = {
  v: 1,
  ok: false,
  max_move_zone: null,
  max_still_zone: null,
  move_limits: null,
  still_limits: null,
  unoccupied_s: null,
}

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

/** The device side of SCHEMA v0.4, without a network and without its own clock. */
export class DeviceSimulator {
  private readonly deviceId: string
  private random: () => number
  /** The small random movement around the temperature of the room. */
  private readonly noise = new Drift(0, 0.1, -0.3, 0.3)
  private roomC = OUTSIDE_C
  /** The moment `roomC` belongs to. */
  private roomAt: number | null = null
  private readonly humidity = new Drift(78, 0.5, 45, 90)
  private readonly light = new Drift(120, 4, 0, 400)
  private presence: Presence = 'occupied'
  private movement: Movement = 'still'
  private distanceCm = 180
  private sensorOk = true
  private radarOk = true
  /** The radar reports the energy of each zone. */
  private energiesOn = true
  /** Firmware from before SCHEMA v0.3: it does not know `radar_live`, and has no `cooling`. */
  private oldFirmware = false
  /** End of the live radar session. */
  private liveUntil = 0
  private booted = false
  private power: StateMessage['ac']['power'] = 'unknown'
  private source: StateMessage['ac']['source'] = null
  /** Since when the AC is known to be off. */
  private offSince: number | null = null
  /** When the running AC session turned on. It does not record sessions: `setCooling` makes them up. */
  private sessionOn: number | null = null
  private sessions: Cooling['sessions'] = []
  /** Start of the compressor rest: the last OFF, or the boot. */
  private restSince: number | null = null
  private lastWait = 0
  private stateSentAt = 0
  private codesLearned = true
  private silent = false
  /** The last infrared code that went out, for the 2 s rule. */
  private irSentAt: number | null = null
  private settings = DEFAULT_SETTINGS
  private ignored: string[] = []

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

  private currentConfig(): Outgoing {
    return this.message('config/current', { ...this.settings, ignored: this.ignored }, true)
  }

  private radarSetup(): Outgoing {
    return this.message('radar/setup', this.radarOk ? RADAR_SETUP : RADAR_SETUP_UNKNOWN, true)
  }

  private cooling(): Outgoing {
    const on_ts = this.sessionOn === null ? null : seconds(this.sessionOn)
    return this.message('cooling', { on_ts, step_min: COOLING_STEP_MIN, sessions: this.sessions }, true)
  }

  /** For trying the cooling forecast: made-up earlier sessions, and an AC that is on for so many minutes. */
  setCooling(sessions: number, minutesOn: number, now: number): Outgoing[] {
    this.sessions = Array.from({ length: sessions }, () => MADE_UP_SESSION)
    this.sessionOn = now - minutesOn * 60_000
    this.offSince = null
    this.power = 'on'
    this.source = 'button'
    this.roomC = cooledFor(minutesOn)
    this.roomAt = now
    return [this.state(now), this.cooling()]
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
      this.currentConfig(),
    ]
    if (!this.oldFirmware) messages.push(this.radarSetup(), this.cooling())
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
        automation: {
          empty_off: this.settings.empty_off,
          empty_timeout_s: this.settings.empty_timeout_s,
        },
        quiet_mode: this.settings.quiet_mode,
      },
      true,
    )
  }

  /** The same in `telemetry` and in `radar/live`. */
  private radarNow() {
    if (!this.radarOk) return { target: null, moving_cm: null, still_cm: null, ok: false }
    const target: Movement | 'none' = this.presence === 'occupied' ? this.movement : 'none'
    return {
      target,
      moving_cm: target === 'moving' ? this.distanceCm : null,
      still_cm: target === 'still' ? this.distanceCm : null,
      ok: true,
    }
  }

  private lightNow() {
    return { lux: Math.round(this.light.next(this.random())), lux_ok: true }
  }

  private radarLive(now: number): Outgoing {
    const radar = this.radarNow()
    const energies =
      radar.target !== null && this.energiesOn
        ? energiesOf(radar.target, this.distanceCm, this.random)
        : { move: null, still: null }
    return this.message(
      'radar/live',
      {
        ts: seconds(now),
        ...radar,
        move_energy: energies.move,
        still_energy: energies.still,
        ...this.lightNow(),
      },
      false,
      0,
    )
  }

  /** Moves the made-up room to `now`, with the AC as it has been since the last time. */
  private settleRoom(now: number): void {
    if (this.roomAt !== null && now > this.roomAt) {
      const cooling = this.power === 'on'
      const share = 1 - Math.exp(-(now - this.roomAt) / (cooling ? COOLING_MS : WARMING_MS))
      this.roomC += ((cooling ? FLOOR_C : OUTSIDE_C) - this.roomC) * share
    }
    this.roomAt = Math.max(now, this.roomAt ?? now)
  }

  telemetry(now: number): Outgoing {
    this.settleRoom(now)
    const temperature = Math.round((this.roomC + this.noise.next(this.random())) * 10) / 10
    const humidity = Math.round(this.humidity.next(this.random()))
    return this.message(
      'telemetry',
      {
        ts: seconds(now),
        temp_c: this.sensorOk ? temperature : null,
        humidity_pct: this.sensorOk ? humidity : null,
        temp_sensor: 'dht22',
        temp_ok: this.sensorOk,
        ...this.lightNow(),
        outlet_temp_c: null,
        outlet_ok: false,
        presence: this.presence,
        radar: this.radarNow(),
      },
      false,
      0,
    )
  }

  /** Call it every second: `state` again during the compressor rest, and `radar/live` during a session. */
  tick(now: number): Outgoing[] {
    const messages: Outgoing[] = []
    if (this.isStateDue(now)) messages.push(this.state(now))
    if (now < this.liveUntil) messages.push(this.radarLive(now))
    return messages
  }

  private isStateDue(now: number): boolean {
    if (this.lastWait === 0) return false
    return this.waitSeconds(now) === 0 || now - this.stateSentAt >= STATE_INTERVAL_MS
  }

  /** The rules of the safety gate in the firmware, in the same order. */
  private refusal(power: Power, now: number): Refusal | null {
    if (!this.codesLearned) return { reason: 'no_code' }
    const gap = this.irSentAt === null ? 0 : this.irSentAt + MIN_SEND_GAP_MS - now
    if (gap > 0) return { reason: 'too_fast', retryAfterS: Math.ceil(gap / 1000) }
    const wait = this.waitSeconds(now)
    if (power === 'on' && wait > 0) return { reason: 'compressor_wait', retryAfterS: wait }
    return null
  }

  /** What the device says about it: `state`, and `cooling` when a session starts or ends. */
  private switchAc(power: Power, source: 'button' | 'app', now: number): Outgoing[] {
    this.settleRoom(now)
    const sessionBefore = this.sessionOn
    if (power === 'off') {
      this.offSince ??= now
      this.sessionOn = null
    } else {
      if (this.offSince !== null && now - this.offSince >= OFF_BEFORE_SESSION_MS) this.sessionOn = now
      this.offSince = null
    }
    this.power = power
    this.source = source
    this.irSentAt = now
    if (power === 'off') this.restSince = now
    const changed = this.sessionOn !== sessionBefore && !this.oldFirmware
    return changed ? [this.state(now), this.cooling()] : [this.state(now)]
  }

  /** The button on the device. When it is refused, the device only shows it on its own screen. */
  pressAcButton(power: Power, now: number): { messages: Outgoing[]; refused: Reason | null; waitSeconds: number } {
    const refusal = this.refusal(power, now)
    if (refusal) return { messages: [], refused: refusal.reason, waitSeconds: refusal.retryAfterS ?? 0 }
    const messages = this.switchAc(power, 'button', now)
    return { messages, refused: null, waitSeconds: this.lastWait }
  }

  /** A message on `cmd` or `config`, and what the device answers. */
  receive(kind: CommandTopicKind, payload: Uint8Array, retained: boolean, now: number): Outgoing[] {
    if (this.silent || payload.byteLength > MAX_OUTGOING_BYTES) return []
    const fields = readObject(payload)
    return kind === 'cmd' ? this.receiveCommand(fields, retained, now) : this.receiveConfig(fields, now)
  }

  private receiveCommand(fields: Fields | null, retained: boolean, now: number): Outgoing[] {
    // An old command is never acted on, and without a readable id there is nobody to answer.
    if (retained || !fields) return []
    const { id, v, type, power } = fields
    if (typeof id !== 'string' || id.length < 1 || id.length > 32) return []

    const refuse = ({ reason, retryAfterS }: Refusal) => {
      const retry = retryAfterS === undefined ? {} : { retry_after_s: retryAfterS }
      return [
        this.message('cmd/result', { id, ok: false, reason, ...retry }, false),
        this.event('cmd_refused', { reason, source: 'app', id, ...retry }, now),
      ]
    }
    const accepted = this.message('cmd/result', { id, ok: true }, false)

    if (v !== 1) return refuse({ reason: 'invalid' })
    if (type === 'ping') return [accepted]
    if (type === 'radar_live' && !this.oldFirmware) {
      this.liveUntil = now + RADAR_LIVE_MS
      return [accepted]
    }
    if (type === 'ir_send' || type === 'ir_learn') return refuse({ reason: 'unsupported' })
    if (type !== 'ac_set' || (power !== 'on' && power !== 'off')) return refuse({ reason: 'invalid' })
    if ('mode' in fields || 'setpoint_c' in fields || 'fan' in fields) return refuse({ reason: 'unsupported' })

    const refusal = this.refusal(power, now)
    if (refusal) return refuse(refusal)
    return [accepted, ...this.switchAc(power, 'app', now)]
  }

  private receiveConfig(fields: Fields | null, now: number): Outgoing[] {
    const refuse = (field?: string) => [
      this.event('cmd_refused', { reason: 'invalid', source: 'app', ...(field && { field }) }, now),
    ]
    if (!fields) return refuse()
    if (fields.v !== 1) return refuse('v')
    const wanted = { ...this.settings, ...fields }
    if (typeof wanted.empty_off !== 'boolean') return refuse('empty_off')
    if (typeof wanted.empty_timeout_s !== 'number') return refuse('empty_timeout_s')
    if ('empty_timeout_s' in fields && !isTimeoutAllowed(wanted.empty_timeout_s)) return refuse('empty_timeout_s')
    if (typeof wanted.quiet_mode !== 'boolean') return refuse('quiet_mode')

    const { empty_off, empty_timeout_s, quiet_mode } = wanted
    this.ignored = IGNORED_SETTINGS.filter((name) => name in fields)
    const changed = this.apply({ empty_off, empty_timeout_s, quiet_mode })
    // Like the firmware: the answer at once, and again after the `state` that a change causes.
    return changed ? [this.currentConfig(), this.state(now), this.currentConfig()] : [this.currentConfig()]
  }

  private apply(settings: Settings): boolean {
    const before = JSON.stringify(this.settings)
    this.settings = settings
    return JSON.stringify(settings) !== before
  }

  get settingsInUse(): Settings {
    return this.settings
  }

  /** The settings menu or the serial console of the device. The console allows other timeouts. */
  changeSettings(change: Partial<Settings>, now: number): Outgoing[] {
    return this.apply({ ...this.settings, ...change }) ? [this.state(now), this.currentConfig()] : []
  }

  toggleCodes(): boolean {
    this.codesLearned = !this.codesLearned
    return this.codesLearned
  }

  /** Silent: it receives commands and settings, and does and says nothing. */
  toggleSilent(): boolean {
    this.silent = !this.silent
    return this.silent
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

  /** The radar gives nothing. A connection during the error is like a start without an answer of the radar. */
  toggleRadarError(now: number): Outgoing[] {
    this.radarOk = !this.radarOk
    return [this.event(this.radarOk ? 'sensor_ok' : 'sensor_error', { sensor: 'radar' }, now)]
  }

  toggleEnergies(): boolean {
    this.energiesOn = !this.energiesOn
    return this.energiesOn
  }

  /** Like other firmware on the same device. The broker keeps its messages, so old firmware must delete them. */
  toggleOldFirmware(now: number): Outgoing[] {
    this.oldFirmware = !this.oldFirmware
    this.liveUntil = now
    const messages = [this.radarSetup(), this.cooling()]
    return this.oldFirmware ? messages.map((message) => ({ ...message, body: null })) : messages
  }

  /** With a constant 0.5 nothing drifts, and every `radar/live` message has the same values. */
  setRandom(random: () => number): void {
    this.random = random
  }
}

type Fields = Record<string, unknown>

function readObject(payload: Uint8Array): Fields | null {
  try {
    const value: unknown = JSON.parse(new TextDecoder().decode(payload))
    return typeof value === 'object' && value !== null && !Array.isArray(value) ? (value as Fields) : null
  } catch {
    return null
  }
}

function seconds(milliseconds: number): number {
  return Math.floor(milliseconds / 1000)
}
