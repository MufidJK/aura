// The room recorder with a real broker: what it saves, what it never saves, and that it only listens.
import { mkdtempSync, readFileSync, readdirSync, rmSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import mqtt from 'mqtt'
import { afterEach, beforeEach, describe, expect, test } from 'vitest'
import { createDevBroker, type DevBroker } from '../tools/broker.ts'
import { appendRecord, byHand, type RoomRecord } from '../tools/room-log.ts'
import { startRecorder, type RecorderOptions } from '../tools/room-recorder.ts'
import { DEV_DEVICE, DEV_MEMBER, DEVICE_ID, pause, until, watch } from './helpers.ts'

let broker: DevBroker
let brokerLog: string[]
let folder: string
let out: string
let clock: number
let cleanup: (() => unknown)[]

const EVENING = new Date(2026, 11, 27, 21, 0, 0).getTime()

beforeEach(async () => {
  brokerLog = []
  broker = await createDevBroker({ mqttPort: 0, wsPort: 0, deviceId: DEVICE_ID, log: (line) => brokerLog.push(line) })
  folder = mkdtempSync(join(tmpdir(), 'aura-recorder-'))
  out = join(folder, 'room')
  clock = EVENING
  cleanup = [() => broker.close(), () => rmSync(folder, { recursive: true, force: true })]
})
afterEach(async () => {
  for (const step of cleanup.reverse()) await step()
})

/** Everything that is in the data folder, as text. */
const saved = () =>
  readdirSync(out)
    .map((name) => readFileSync(join(out, name), 'utf8'))
    .join('')

function record(options: Partial<RecorderOptions> = {}) {
  const records: RoomRecord[] = []
  const lines: string[] = []
  const recorder = startRecorder({
    url: `ws://127.0.0.1:${broker.wsPort}/`,
    deviceId: DEVICE_ID,
    username: DEV_MEMBER.username,
    password: DEV_MEMBER.password,
    out,
    now: () => clock,
    reconnectPeriod: 100,
    log: (line) => lines.push(line),
    onRecord: (entry) => records.push(entry),
    ...options,
  })
  cleanup.push(() => recorder.stop())
  const of = <Kind extends RoomRecord['kind']>(kind: Kind) =>
    records.filter((entry): entry is Extract<RoomRecord, { kind: Kind }> => entry.kind === kind)
  return { recorder, records, lines, of }
}

async function connected(options: Partial<RecorderOptions> = {}) {
  const run = record(options)
  await until(() => run.of('recorder').some((entry) => entry.online), 'connected')
  await pause(50) // the subscription
  return run
}

/** A device that publishes exactly what the test says. */
async function device() {
  const client = await mqtt.connectAsync(`mqtt://127.0.0.1:${broker.mqttPort}`, { ...DEV_DEVICE, reconnectPeriod: 0 })
  client.on('error', () => {})
  cleanup.push(() => client.end(true))
  return (topic: string, body: object | string, retain = false) =>
    client.publishAsync(`aura/${DEVICE_ID}/${topic}`, typeof body === 'string' ? body : JSON.stringify({ v: 1, ...body }), {
      qos: 1,
      retain,
    })
}

const reading = (changes: object = {}) => ({
  ts: 1798390800,
  temp_c: 29.5,
  humidity_pct: 78,
  temp_sensor: 'dht22',
  temp_ok: true,
  lux: 4321,
  lux_ok: true,
  outlet_temp_c: 17.25,
  outlet_ok: true,
  presence: 'occupied',
  radar: { target: 'still', moving_cm: null, still_cm: 187, ok: true },
  ...changes,
})
const state = (power: 'on' | 'off' | 'unknown', source: string | null, wait = 0, changes: object = {}) => ({
  ts: 1798390800,
  ac: { power, mode: null, setpoint_c: null, fan: null, source, confirmed: false },
  compressor_wait_s: wait,
  automation: { empty_off: true, empty_timeout_s: 900 },
  quiet_mode: false,
  ...changes,
})

/** Publishes a reading last, so that everything sent before it has arrived when it is there. */
async function arrived(send: Awaited<ReturnType<typeof device>>, run: ReturnType<typeof record>) {
  const before = run.of('reading').length
  await send('telemetry', reading({ temp_c: 11.5 }))
  await until(() => run.of('reading').length > before, 'the reading')
}

describe('what is saved', () => {
  test('readings, AC changes, and online or offline, one line each', async () => {
    const send = await device()
    await send('status', { online: true, fw: '1.0', ts: 1798390800 }, true)
    await send('state', state('off', 'button'), true)
    const run = await connected()
    await send('telemetry', reading())
    await until(() => run.of('reading').length === 1, 'the reading')
    await run.recorder.stop()

    const lines = saved().trimEnd().split('\n').map((line) => JSON.parse(line))
    const at = lines[0].at
    expect(lines).toEqual([
      { at, kind: 'recorder', online: true },
      { at, kind: 'device', online: true, ts: 1798390800 },
      { at, kind: 'ac', ts: 1798390800, power: 'off', source: 'button', snapshot: true },
      { at, kind: 'reading', ts: 1798390800, temp_c: 29.5, humidity_pct: 78, temp_ok: true },
      { at, kind: 'recorder', online: false },
    ])
    expect(readdirSync(out)).toEqual(['room-2026-12-27.jsonl'])
  })

  test('never presence, radar, light, WiFi names, or the login', async () => {
    const send = await device()
    const run = await connected()
    const secrets = { wifi_ssid: 'SSID-SENTINEL', password: 'PASSWORD-SENTINEL' }
    await send('status', { online: true, fw: 'FW-SENTINEL', ts: 1, ...secrets }, true)
    await send('state', state('on', 'app', 0, { ...secrets, quiet_mode: true }), true)
    await send('event', { ts: 1, type: 'remote_seen', detail: { power: 'off', ...secrets } })
    await send('event', { ts: 1, type: 'cmd_refused', detail: { reason: 'too_fast', id: 'ID-SENTINEL' } })
    await send('telemetry', reading(secrets))
    await arrived(send, run)
    await run.recorder.stop()

    const text = saved() + run.lines.join('\n')
    for (const word of [
      'SENTINEL', 'presence', 'occupied', 'radar', 'still', '187', 'lux', '4321', 'outlet', '17.25',
      'wifi', 'ssid', 'quiet', 'empty', 'automation_', DEV_MEMBER.username, DEV_MEMBER.password,
    ]) {
      expect(text).not.toContain(word)
    }
    const allowed = ['at', 'kind', 'ts', 'temp_c', 'humidity_pct', 'temp_ok', 'power', 'source', 'online', 'snapshot']
    const keys = saved()
      .trimEnd()
      .split('\n')
      .flatMap((line) => Object.keys(JSON.parse(line)))
    expect([...new Set(keys)].sort()).toEqual([...allowed].sort())
  })

  test('a sensor that does not work', async () => {
    const send = await device()
    const run = await connected()
    await send('telemetry', reading({ temp_c: null, humidity_pct: null, temp_ok: false }))
    await until(() => run.of('reading').length === 1, 'the reading')
    expect(run.of('reading')[0]).toMatchObject({ temp_c: null, humidity_pct: null, temp_ok: false })
  })

  test('the time of the laptop, whatever the clock of the device says', async () => {
    const send = await device()
    const run = await connected()
    for (const ts of [1798390800, 1000, 4000000000, null]) {
      clock += 15_000
      await send('telemetry', reading({ ts }))
      await until(() => run.of('reading').some((entry) => entry.ts === ts), `ts ${ts}`)
    }
    expect(run.of('reading').map((entry) => Date.parse(entry.at) - EVENING)).toEqual([15_000, 30_000, 45_000, 60_000])
    expect(readdirSync(out)).toEqual(['room-2026-12-27.jsonl'])
  })

  test('a new file after midnight', async () => {
    const send = await device()
    clock = new Date(2026, 11, 27, 23, 59, 50).getTime()
    const run = await connected()
    await arrived(send, run)
    clock += 15_000
    await arrived(send, run)
    expect(readdirSync(out)).toEqual(['room-2026-12-27.jsonl', 'room-2026-12-28.jsonl'])
  })
})

describe('AC changes', () => {
  const changes = (run: ReturnType<typeof record>) =>
    run.of('ac').map((entry) => `${entry.power} ${entry.source}${entry.snapshot ? ' snapshot' : ''}`)

  test('one line for a change, not for every state of the compressor rest', async () => {
    const send = await device()
    await send('state', state('off', 'button', 100), true)
    const run = await connected()
    for (const wait of [95, 90, 5, 0]) await send('state', state('off', 'button', wait), true)
    await send('state', state('on', 'app'), true)
    await send('state', state('on', 'app', 0, { quiet_mode: true }), true)
    await send('state', state('off', 'app', 180), true)
    await arrived(send, run)
    expect(changes(run)).toEqual(['off button snapshot', 'on app', 'off app'])
  })

  test('a second OFF of the same kind shows in the compressor rest, and is a change', async () => {
    // After an ON that the device did not notice, this is the only sign of the OFF.
    const send = await device()
    await send('state', state('off', 'app'), true)
    const run = await connected()
    await send('state', state('off', 'app', 180), true)
    await send('state', state('off', 'app', 175), true)
    await arrived(send, run)
    expect(changes(run)).toEqual(['off app snapshot', 'off app'])
  })

  test('the original remote, every time it is heard', async () => {
    const send = await device()
    await send('state', state('off', 'remote'), true)
    const run = await connected()
    await send('event', { ts: 1, type: 'remote_seen', detail: { power: 'off' } })
    await arrived(send, run)
    expect(changes(run)).toEqual(['off remote snapshot', 'off remote'])
  })

  test('a retained event or reading is old, and not saved', async () => {
    const send = await device()
    await send('telemetry', reading(), true)
    await send('event', { ts: 1, type: 'remote_seen', detail: { power: 'on' } }, true)
    const run = await connected()
    await arrived(send, run)
    expect(changes(run)).toEqual([])
    expect(run.of('reading')).toHaveLength(1)
  })
})

describe('the connection', () => {
  test('it only reads: nothing is published, also not when the connection is cut', async () => {
    const seen: string[] = []
    const listener = await mqtt.connectAsync(`mqtt://127.0.0.1:${broker.mqttPort}`, { ...DEV_MEMBER, reconnectPeriod: 0 })
    listener.on('message', (topic) => seen.push(topic.replace(`aura/${DEVICE_ID}/`, '')))
    cleanup.push(() => listener.end(true))
    await listener.subscribeAsync('aura/#', { qos: 1 })

    const send = await device()
    const run = await connected()
    await arrived(send, run)
    broker.dropConnections() // a Last Will of the recorder would be sent now
    await until(() => run.of('recorder').length === 3, 'connected again')
    await run.recorder.stop()
    await pause(200)

    expect(seen).toEqual(['telemetry'])
    expect(brokerLog.filter((line) => line.includes('publish denied'))).toEqual([])
  })

  test('it listens to status, telemetry, state, and event, and to nothing else', async () => {
    const send = await device()
    const run = await connected()
    await send('config/current', { empty_off: true, empty_timeout_s: 900, quiet_mode: false, ignored: [] }, true)
    await send('cmd/result', { id: 'c-1', ok: true })
    await send('radar/live', 'not even read')
    await send('radar/setup', 'not even read', true)
    await arrived(send, run)
    expect(run.recorder.received()).toBe(1)
  })

  test('its own client id: it does not throw off the dashboard, or a second recorder', async () => {
    const dashboard = watch(broker.wsPort)
    cleanup.push(() => dashboard.transport.disconnect())
    await until(() => dashboard.last() === 'connected', 'dashboard')
    const first = await connected()
    const second = await connected({ out: join(folder, 'second') })
    await pause(300)
    expect(dashboard.states).toEqual(['connecting', 'connected'])
    expect(first.of('recorder')).toHaveLength(1)
    expect(second.of('recorder')).toHaveLength(1)
    expect(broker.memberCount()).toBe(3)
  })

  test('a broken message is left out, with one line that does not repeat it', async () => {
    const send = await device()
    const run = await connected()
    await send('telemetry', 'BROKEN-SENTINEL{')
    await send('telemetry', JSON.stringify({ ...reading(), v: 2, note: 'BROKEN-SENTINEL' }))
    await send('telemetry', { temp_c: 'BROKEN-SENTINEL' })
    await send('state', '')
    await arrived(send, run)
    expect(run.of('reading')).toHaveLength(1)
    expect(run.lines.filter((line) => /left out/.test(line)).length).toBeGreaterThan(0)
    expect(run.lines.join('\n') + saved()).not.toContain('SENTINEL')
  })

  test('after a lost connection it connects again by itself, and records the gap', async () => {
    const send = await device()
    await send('state', state('off', 'button'), true)
    const run = await connected()
    await arrived(send, run)
    clock += 5 * 60_000
    broker.dropConnections()
    await until(() => run.of('recorder').length === 3, 'connected again')
    const again = await device()
    await pause(50)
    await arrived(again, run)

    expect(run.of('recorder').map((entry) => entry.online)).toEqual([true, false, true])
    expect(run.records.map((entry) => entry.kind)).toEqual(['recorder', 'ac', 'reading', 'recorder', 'recorder', 'ac', 'reading'])
    // What the broker repeats is marked: it is not a change.
    expect(run.of('ac').map((entry) => entry.snapshot)).toEqual([true, true])
    expect(run.of('reading')).toHaveLength(2) // nothing is filled in
  })

  test('a restart on the same day adds to the same file', async () => {
    const send = await device()
    const first = await connected()
    await arrived(send, first)
    await first.recorder.stop()
    clock += 60_000
    const second = await connected()
    await arrived(send, second)

    expect(readdirSync(out)).toHaveLength(1)
    expect(saved().match(/"kind":"reading"/g)).toHaveLength(2)
    expect(second.recorder.statusLine()).toContain('2 readings today')
  })

  test('a refused login is said without the login, and saves nothing', async () => {
    let refused = false
    const run = record({ password: 'WRONG-SENTINEL', onRefused: () => (refused = true) })
    await until(() => refused, 'refused')
    await pause(250)
    expect(run.records).toEqual([])
    expect(broker.connectionAttempts()).toBe(1)
    const text = run.lines.join('\n')
    expect(text).toContain('refused')
    expect(text).not.toContain('SENTINEL')
    expect(text).not.toContain(DEV_MEMBER.username)
  })
})

describe('the calm line', () => {
  test('says the temperature, the AC, the readings of today, and the last message', async () => {
    const send = await device()
    const run = await connected()
    expect(run.recorder.statusLine()).toBe('temperature not yet | AC unknown | 0 readings today | no message yet')
    await send('state', state('off', 'button'), true)
    await send('telemetry', reading({ temp_c: 28.4 }))
    await until(() => run.of('reading').length === 1, 'the reading')
    clock += 5_000
    expect(run.recorder.statusLine()).toBe('temperature 28.4 °C | AC off | 1 reading today | last message 5 s ago')
  })

  test('shows a time by hand, until the device notices a change', async () => {
    const send = await device()
    await send('state', state('off', 'button'), true)
    const run = await connected()
    await arrived(send, run)
    clock += 120_000
    const entry = byHand({ power: 'on', time: '21:01' }, clock)
    appendRecord(out, entry.at, entry.record) // as `npm run record:ac` does, in another process
    expect(run.recorder.statusLine()).toContain('AC on (by hand)')
    clock += 60_000
    await send('state', state('off', 'app', 180), true)
    await arrived(send, run)
    expect(run.recorder.statusLine()).toContain('AC off |')
  })

  test('is printed every few minutes, and a warning after 2 minutes without a reading', async () => {
    const send = await device()
    const run = await connected()
    await arrived(send, run)
    run.lines.length = 0
    const tickFor = (seconds: number) => {
      for (let s = 0; s < seconds; s += 5) {
        clock += 5_000
        run.recorder.tick()
      }
    }
    tickFor(115)
    expect(run.lines).toEqual([])
    tickFor(10)
    expect(run.lines).toHaveLength(1)
    expect(run.lines[0]).toContain('no reading for 2 minutes')
    tickFor(55)
    expect(run.lines).toHaveLength(2) // the line of minute 3, with the warning
    expect(run.lines[1]).toMatch(/readings? today.*no reading for/)

    await arrived(send, run)
    run.lines.length = 0
    expect(run.recorder.statusLine()).not.toContain('no reading')
    tickFor(100)
    expect(run.lines).toEqual([])
  })
})
