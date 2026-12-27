// The network side of the room recorder. It only listens: it never publishes, sets no Last
// Will, and has its own random client ID, so it cannot throw the dashboard or the device off
// the broker. What is written is decided in room-log.ts.
import { mkdirSync } from 'node:fs'
import mqtt from 'mqtt'
import { createMessageParser } from '../src/contract/parse.ts'
import { deviceTopics, parseTopic } from '../src/contract/topics.ts'
import { appendRecord, dayFile, keptFrom, localTime, readRecords, type Power, type RoomRecord } from './room-log.ts'

/** The topics that are listened to: no settings, no answers to commands, no radar. */
const LISTENED = ['status', 'telemetry', 'state', 'event']
// CONNACK codes 4 (bad user name or password) and 5 (not authorized).
const LOGIN_REFUSED = [4, 5]
const NO_READING_MS = 2 * 60_000
const STATUS_EVERY_MS = 3 * 60_000

export interface RecorderOptions {
  url: string
  deviceId: string
  username: string
  password: string
  /** A folder outside the repository: see `checkOutFolder`. */
  out: string
  now?: () => number
  reconnectPeriod?: number
  log?: (line: string) => void
  onRecord?: (record: RoomRecord) => void
  onRefused?: () => void
}

type AcChange = { power: Power; source: string | null; wait: number }

function randomClientId(): string {
  const bytes = crypto.getRandomValues(new Uint8Array(8))
  return `rec-${Array.from(bytes, (byte) => byte.toString(16).padStart(2, '0')).join('')}`
}

export function startRecorder(options: RecorderOptions) {
  const { url, deviceId, username, password, out } = options
  const { now = Date.now, reconnectPeriod = 3000, log = () => {}, onRecord = () => {}, onRefused = () => {} } = options
  mkdirSync(out, { recursive: true })

  const parse = createMessageParser(deviceId)
  const topics = deviceTopics(deviceId).filter((topic) => LISTENED.includes(parseTopic(deviceId, topic)!))

  let online = false
  let wasOnline = false
  let toldUnreachable = false
  let ended = false
  let received = 0
  /** The last AC line since the connection started, to write a change once. */
  let written: AcChange | null = null
  /** What the device said last about the AC, and since when it says so. */
  let device: { power: Power; source: string | null; since: number } | null = null
  let temperature: number | null | undefined
  let lastMessageAt: number | null = null
  let lastReadingAt = now()
  let lastStatusAt = now()
  let warned = false

  const save = (record: RoomRecord, at: number) => {
    try {
      appendRecord(out, at, record)
    } catch (error) {
      log(`WARNING: could not write to the data folder (${(error as NodeJS.ErrnoException).code ?? 'error'})`)
      return
    }
    onRecord(record)
  }

  const saveRecorder = (connected: boolean) => {
    const at = now()
    online = connected
    save({ at: localTime(at), kind: 'recorder', online: connected }, at)
  }

  const receive = (topic: string, payload: Uint8Array, retained: boolean) => {
    received += 1
    const at = now()
    lastMessageAt = at
    const result = parse(topic, payload)
    if (!result.ok) {
      // Only the kind of the topic and the kind of the problem: never the content.
      log(`left out a message on ${parseTopic(deviceId, topic) ?? 'another topic'}: ${result.reason}`)
      return
    }
    const { message } = result
    // A retained reading or event is from the past. Status and state are what is true now.
    if (retained && (message.kind === 'telemetry' || message.kind === 'event')) return
    const kept = keptFrom(message)
    if (!kept) return

    if (kept.kind === 'reading') {
      temperature = kept.temp_ok ? kept.temp_c : null
      lastReadingAt = at
      warned = false
    }
    // After the device was away, its next state may only repeat an old change.
    if (kept.kind === 'device' && !kept.online) written = null

    if (kept.kind !== 'ac') return save({ at: localTime(at), ...kept }, at)

    const fromState = message.kind === 'state'
    const wait = message.kind === 'state' ? message.body.compressor_wait_s : 0
    const snapshot = fromState && written === null
    // Every OFF starts a new compressor rest, so a longer rest is a new OFF.
    const changed =
      !fromState ||
      written === null ||
      written.power !== kept.power ||
      written.source !== kept.source ||
      (kept.power === 'off' && wait > written.wait)
    written = { power: kept.power, source: kept.source, wait }
    const repeats = snapshot && device?.power === kept.power && device.source === kept.source
    if (changed && !repeats) device = { power: kept.power, source: kept.source, since: at }
    if (changed) save({ at: localTime(at), ...kept, ...(snapshot && { snapshot: true as const }) }, at)
  }

  const client = mqtt.connect(url, {
    username,
    password,
    clientId: randomClientId(),
    clean: true,
    keepalive: 30,
    connectTimeout: 10_000,
    reconnectPeriod,
    reconnectOnConnackError: true,
    resubscribe: false,
  })

  const stop = (): Promise<void> => {
    if (ended) return Promise.resolve()
    ended = true
    if (online) saveRecorder(false)
    client.removeAllListeners()
    // MQTT.js can still report an error for the socket it is closing.
    client.on('error', () => {})
    return new Promise((resolve) => client.end(true, () => resolve()))
  }

  client.on('connect', () => {
    written = null
    wasOnline = true
    saveRecorder(true)
    client.subscribe(topics, { qos: 1 }, (error) => {
      if (error) log('WARNING: the broker refused the subscription. Nothing can be recorded.')
    })
    log('connected to the broker, only listening')
  })
  client.on('message', (topic, payload, packet) => receive(topic, payload, packet.retain))
  client.on('error', (error) => {
    if (!('code' in error) || !LOGIN_REFUSED.includes(error.code as number)) return
    log('the broker refused the email or the password')
    void stop()
    onRefused()
  })
  client.on('close', () => {
    if (online) {
      saveRecorder(false)
      log('connection lost: trying again. Nothing is filled in for this time.')
    } else if (!wasOnline && !toldUnreachable) {
      toldUnreachable = true
      log('cannot reach the broker yet: trying again')
    }
  })

  const minutesWithoutReading = () => Math.floor((now() - lastReadingAt) / 60_000)

  /** The AC as the device says it, or a later time by hand from the file of today. */
  function acNow(today: RoomRecord[]): string {
    let hand: { power: Power; at: number } | null = null
    for (const record of today) {
      if (record.kind !== 'ac' || record.source !== 'hand') continue
      const at = Date.parse(record.at)
      if (at <= now() && at >= (hand?.at ?? device?.since ?? 0)) hand = { power: record.power, at }
    }
    return hand ? `${hand.power} (by hand)` : (device?.power ?? 'unknown')
  }

  function statusLine(): string {
    const today = readRecords(dayFile(out, now()))
    const count = today.filter((record) => record.kind === 'reading').length
    const celsius = temperature === undefined ? 'not yet' : temperature === null ? 'sensor not working' : `${temperature.toFixed(1)} °C`
    const last = lastMessageAt === null ? 'no message yet' : `last message ${Math.round((now() - lastMessageAt) / 1000)} s ago`
    const stale = now() - lastReadingAt >= NO_READING_MS ? ` | WARNING: no reading for ${minutesWithoutReading()} minutes` : ''
    return `temperature ${celsius} | AC ${acNow(today)} | ${count} reading${count === 1 ? '' : 's'} today | ${last}${stale}`
  }

  /** Call it every few seconds. */
  function tick(): void {
    if (ended) return
    if (now() - lastStatusAt >= STATUS_EVERY_MS) {
      lastStatusAt = now()
      // The line says it too, so it is not said a second time.
      if (now() - lastReadingAt >= NO_READING_MS) warned = true
      log(statusLine())
    } else if (!warned && now() - lastReadingAt >= NO_READING_MS) {
      warned = true
      log(`WARNING: no reading for ${minutesWithoutReading()} minutes. Is the device on, and is this laptop online?`)
    }
  }

  return { stop, statusLine, tick, received: () => received }
}
