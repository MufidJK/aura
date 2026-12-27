import { readFileSync } from 'node:fs'
import mqtt from 'mqtt'
import { beforeEach, describe, expect, test } from 'vitest'
import { radarSetup, radarSetupUnknown } from '../src/contract/fixtures.ts'
import { buildAcSet, buildRadarLive } from '../src/contract/outgoing.ts'
import { createMessageParser } from '../src/contract/parse.ts'
import { commandTopics, deviceTopics } from '../src/contract/topics.ts'
import { createDeviceClient } from '../tools/device-client.ts'
import { DeviceSimulator, type Outgoing } from '../tools/device-simulator.ts'
import { DEV_DEVICE, DEV_MEMBER, DEVICE_ID, freeBroker, until } from './helpers.ts'

const START = 1798790400_000
/** After the compressor rest that follows the start. */
const READY = START + 180_000
const ACCEPTED = { v: 1, id: 'c-1', ok: true }
const parse = createMessageParser(DEVICE_ID)
let device: DeviceSimulator
beforeEach(() => {
  device = new DeviceSimulator(DEVICE_ID, () => 0.5)
  device.connect(START)
})

const cmd = (payload: string | object, now = READY, retained = false) =>
  device.receive(
    'cmd',
    new TextEncoder().encode(typeof payload === 'string' ? payload : JSON.stringify(payload)),
    retained,
    now,
  )
const kinds = (messages: Outgoing[]) => messages.map((message) => message.topic.replace(`aura/${DEVICE_ID}/`, ''))
const bodies = (messages: Outgoing[]) => messages.map((message) => message.body as Record<string, any>)
const live = (messages: Outgoing[]) => bodies(messages.filter((message) => message.topic.endsWith('/radar/live')))
const fits = (messages: Outgoing[]) => {
  for (const { topic, body } of messages) expect(parse(topic, JSON.stringify(body))).toMatchObject({ ok: true })
}
/** One `radar/live` message of a session that has just started. */
const frame = (now = READY) => {
  cmd(buildRadarLive('c-1'), now)
  return live(device.tick(now))[0]!
}
const telemetry = () => device.telemetry(READY).body as Record<string, any>
const liveCount = (from: number, seconds: number) => {
  let count = 0
  for (let s = 0; s <= seconds; s++) count += live(device.tick(from + s * 1000)).length
  return count
}

describe('radar/setup', () => {
  test('is sent at every connection, retained, after config/current', () => {
    device = new DeviceSimulator(DEVICE_ID)
    expect(kinds(device.connect(START))).toEqual(['status', 'state', 'config/current', 'radar/setup', 'cooling', 'update', 'event'])
    const again = device.connect(START)
    expect(kinds(again)).toEqual(['status', 'state', 'config/current', 'radar/setup', 'cooling', 'update'])
    expect(again[3]).toMatchObject({ body: radarSetup, retain: true, qos: 1 })
    expect(again[3]!.body).toEqual(radarSetup)
    fits(again)
  })
  test('says ok: false when the radar did not answer', () => {
    device.toggleRadarError(START)
    const setup = device.connect(START)[3]!
    expect(setup.body).toEqual(radarSetupUnknown)
    fits([setup])
  })
})

describe('radar_live', () => {
  test('one message per second for 60 s, then nothing', () => {
    expect(live(device.tick(READY))).toEqual([])
    cmd(buildRadarLive('c-1'))
    expect(liveCount(READY, 200)).toBe(60)
  })
  test('also 60 when the timer runs between the seconds of the command', () => {
    cmd(buildRadarLive('c-1'))
    expect(liveCount(READY + 400, 200)).toBe(60)
  })
  test('the same command again starts a new 60 s', () => {
    cmd(buildRadarLive('c-1'))
    expect(liveCount(READY, 29)).toBe(30)
    cmd(buildRadarLive('c-2'), READY + 30_000)
    expect(liveCount(READY + 30_000, 200)).toBe(60)
  })
  test('the message is not retained and has QoS 0', () => {
    cmd(buildRadarLive('c-1'))
    device.tick(READY)
    const messages = device.tick(READY + 1000)
    expect(messages).toHaveLength(1)
    expect(messages[0]).toMatchObject({ topic: 'aura/aura-01/radar/live', retain: false, qos: 0 })
    fits(messages)
  })
  test('comes together with the state messages of the compressor rest', () => {
    cmd(buildRadarLive('c-1'), START)
    expect(kinds(device.tick(START + 5000))).toEqual(['state', 'radar/live'])
  })
  test('only the result is the answer: in the compressor rest, without codes, and with other fields', () => {
    expect(bodies(cmd(buildRadarLive('c-1'), START + 1000))).toEqual([ACCEPTED])
    device.toggleCodes()
    const answer = cmd({ ...JSON.parse(buildRadarLive('c-1')), power: 'on', mode: 'cool', other: 1 })
    expect(kinds(answer)).toEqual(['cmd/result'])
    expect(bodies(answer)).toEqual([ACCEPTED])
    expect(device.state(READY).body).toMatchObject({ ac: { power: 'unknown', source: null } })
  })
  test('has no part in the 2 s between AC commands', () => {
    cmd(buildRadarLive('c-1'), READY)
    expect(bodies(cmd(buildAcSet('c-2', 'on'), READY + 1))[0]).toMatchObject({ ok: true })
    expect(bodies(cmd(buildRadarLive('c-1'), READY + 2))).toEqual([ACCEPTED])
    expect(bodies(cmd(buildAcSet('c-3', 'off'), READY + 1000))[0]).toMatchObject({ reason: 'too_fast' })
  })
  test('a retained one, one without an id, and one for a silent device get no answer and no data', () => {
    expect(cmd(buildRadarLive('c-1'), READY, true)).toEqual([])
    expect(cmd({ v: 1, type: 'radar_live' })).toEqual([])
    device.toggleSilent()
    expect(cmd(buildRadarLive('c-1'))).toEqual([])
    expect(live(device.tick(READY))).toEqual([])
  })
  test('a wrong version is refused as invalid', () => {
    const answer = cmd({ v: 2, id: 'c-1', type: 'radar_live' })
    expect(kinds(answer)).toEqual(['cmd/result', 'event'])
    expect(bodies(answer)[0]).toEqual({ v: 1, id: 'c-1', ok: false, reason: 'invalid' })
    expect(live(device.tick(READY))).toEqual([])
  })
  test('a new connection does not end the session', () => {
    cmd(buildRadarLive('c-1'))
    device.connect(READY + 10_000)
    expect(liveCount(READY + 10_000, 200)).toBe(50)
  })
})

describe('what the radar sees', () => {
  const LIMITS = { move: radarSetup.move_limits, still: radarSetup.still_limits }
  const DISTANCES = Array.from({ length: 601 }, (_, cm) => cm)
  let turn = 0
  const RANDOMS: [string, () => number][] = [
    ['0', () => 0],
    ['0.5', () => 0.5],
    ['1', () => 1],
    ['0 and 1 in turn', () => turn++ % 2],
    ['1 and 0 in turn', () => (turn++ + 1) % 2],
    ['1 every third time', () => (turn++ % 3 === 0 ? 1 : 0)],
    ['any', Math.random],
  ]
  const at = (cm: number) => {
    device.changeDistance(-1000)
    device.changeDistance(cm)
    const seen = frame()
    for (const energy of [...seen.move_energy, ...seen.still_energy]) {
      expect(Number.isInteger(energy) && energy >= 0 && energy <= 100).toBe(true)
    }
    expect(seen.still_energy.slice(0, 2)).toEqual([0, 0])
    return seen
  }
  const zoneOf = (cm: number) => Math.min(8, Math.floor(cm / 75))
  /** The only zone with the highest energy. */
  const strongest = (energies: number[]) => {
    const highest = Math.max(...energies)
    expect(energies.filter((energy) => energy === highest)).toHaveLength(1)
    return energies.indexOf(highest)
  }
  const reached = (energies: number[], limits: number[]) =>
    energies.some((energy, zone) => limits[zone]! > 0 && energy >= limits[zone]!)

  describe.each(RANDOMS)('random: %s', (_, random) => {
    beforeEach(() => {
      turn = 0
      device.setRandom(random)
    })
    test('somebody still: the strongest still zone is theirs, and no movement', () => {
      for (const cm of DISTANCES) {
        const seen = at(cm)
        expect(seen).toMatchObject({ ok: true, target: 'still', moving_cm: null, still_cm: cm })
        // Zones 0 and 1 do not measure "still", so the nearest zone that can see it is 2.
        const zone = Math.max(2, zoneOf(cm))
        expect(strongest(seen.still_energy), `${cm} cm`).toBe(zone)
        expect(seen.still_energy[zone]).toBeGreaterThan(LIMITS.still[zone]!)
        expect(reached(seen.move_energy, LIMITS.move), `${cm} cm`).toBe(false)
      }
    })
    test('somebody moving: the strongest movement zone is theirs, and no still', () => {
      device.setMovement('moving')
      for (const cm of DISTANCES) {
        const seen = at(cm)
        expect(seen).toMatchObject({ ok: true, target: 'moving', moving_cm: cm, still_cm: null })
        const zone = zoneOf(cm)
        expect(strongest(seen.move_energy), `${cm} cm`).toBe(zone)
        expect(seen.move_energy[zone]).toBeGreaterThan(LIMITS.move[zone]!)
        expect(reached(seen.still_energy, LIMITS.still), `${cm} cm`).toBe(false)
      }
    })
    test.each(['leaving', 'empty', 'unknown'] as const)('nobody (%s): no zone reaches its limit', (presence) => {
      device.setPresence(presence)
      for (const movement of ['moving', 'still'] as const) {
        device.setMovement(movement)
        const seen = at(200)
        expect(seen).toMatchObject({ ok: true, target: 'none', moving_cm: null, still_cm: null })
        expect(reached(seen.move_energy, LIMITS.move)).toBe(false)
        expect(reached(seen.still_energy, LIMITS.still)).toBe(false)
      }
    })
  })

  test('says the same as telemetry', () => {
    for (const presence of ['occupied', 'empty'] as const) {
      for (const movement of ['moving', 'still'] as const) {
        device.setPresence(presence)
        device.setMovement(movement)
        const { ok, target, moving_cm, still_cm } = frame()
        expect(telemetry().radar).toEqual({ ok, target, moving_cm, still_cm })
      }
    }
  })
  test('a constant random gives the same frame every time', () => {
    expect(frame()).toEqual(frame())
  })
  test('the light is one value for telemetry and radar/live, without jumps', () => {
    device.setRandom(() => 1)
    let last = telemetry().lux
    for (let i = 0; i < 20; i++) {
      for (const lux of [frame().lux, telemetry().lux]) {
        expect(Number.isInteger(lux)).toBe(true)
        expect(lux - last).toBe(4)
        last = lux
      }
    }
  })
})

describe('errors', () => {
  test('radar error: null in both messages, light still works, with an event', () => {
    const broken = device.toggleRadarError(READY)
    expect(bodies(broken)).toEqual([
      { v: 1, ts: READY / 1000, type: 'sensor_error', detail: { sensor: 'radar' } },
    ])
    const nothing = { ok: false, target: null, moving_cm: null, still_cm: null }
    expect(telemetry()).toMatchObject({ radar: nothing, lux: 120, lux_ok: true })
    expect(frame()).toEqual({
      v: 1,
      ts: READY / 1000,
      ...nothing,
      move_energy: null,
      still_energy: null,
      lux: 120,
      lux_ok: true,
    })
    fits([...broken, ...device.tick(READY), device.telemetry(READY)])

    expect(bodies(device.toggleRadarError(READY))[0]).toMatchObject({ type: 'sensor_ok', detail: { sensor: 'radar' } })
    expect(frame()).toMatchObject({ ok: true, target: 'still' })
    expect(telemetry().radar.ok).toBe(true)
  })
  test('without energies per zone, the rest is still there', () => {
    expect(device.toggleEnergies()).toBe(false)
    expect(frame()).toMatchObject({ ok: true, target: 'still', still_cm: 180, move_energy: null, still_energy: null })
    fits(device.tick(READY))
    expect(device.toggleEnergies()).toBe(true)
    expect(frame().move_energy).toHaveLength(9)
  })
})

describe('old firmware', () => {
  test('does not know radar_live, and has no radar/setup, cooling and update', () => {
    cmd(buildRadarLive('c-1'))
    expect(device.toggleOldFirmware(READY)).toEqual([
      { topic: 'aura/aura-01/radar/setup', body: null, retain: true, qos: 1 },
      { topic: 'aura/aura-01/cooling', body: null, retain: true, qos: 1 },
      { topic: 'aura/aura-01/update', body: null, retain: true, qos: 1 },
    ])
    expect(live(device.tick(READY))).toEqual([])
    expect(kinds(device.connect(READY))).toEqual(['status', 'state', 'config/current'])
    const answer = cmd(buildRadarLive('c-2'))
    fits(answer)
    expect(bodies(answer)).toEqual([
      { v: 1, id: 'c-2', ok: false, reason: 'invalid' },
      { v: 1, ts: READY / 1000, type: 'cmd_refused', detail: { reason: 'invalid', source: 'app', id: 'c-2' } },
    ])
    expect(live(device.tick(READY))).toEqual([])
  })
  test('back to new: radar/setup, cooling and update again, but not the session from before', () => {
    cmd(buildRadarLive('c-1'))
    device.toggleOldFirmware(READY)
    const [setup, ...others] = device.toggleOldFirmware(READY)
    expect(kinds(others)).toEqual(['cooling', 'update'])
    expect(setup).toEqual({ topic: 'aura/aura-01/radar/setup', body: radarSetup, retain: true, qos: 1 })
    expect(live(device.tick(READY))).toEqual([])
    expect(frame()).toMatchObject({ ok: true })
  })
  test('really removes the retained radar/setup from the broker', async () => {
    const broker = await freeBroker()
    const client = createDeviceClient({
      simulator: device,
      deviceId: DEVICE_ID,
      host: '127.0.0.1',
      port: broker.mqttPort,
      ...DEV_DEVICE,
    })
    const member = await mqtt.connectAsync(`mqtt://127.0.0.1:${broker.mqttPort}`, { ...DEV_MEMBER, reconnectPeriod: 0 })
    try {
      const received: string[] = []
      member.on('message', (_, payload) => received.push(payload.toString()))
      await member.subscribeAsync('aura/aura-01/radar/setup')
      client.connect()
      await until(() => received.length === 1, 'radar/setup')
      expect(JSON.parse(received[0]!)).toEqual(radarSetup)
      client.send(device.toggleOldFirmware(READY))
      await until(() => received.length === 2, 'the empty message')
      expect(received[1]).toBe('')
    } finally {
      member.end(true)
      client.lose()
      await broker.close()
    }
  })
})

test('the example access rules of Mosquitto have every topic of the contract', () => {
  const rules = readFileSync(new URL('../tools/mosquitto/acl.example.txt', import.meta.url), 'utf8').split(/\r?\n/)
  const topics = (access: string) =>
    rules.filter((rule) => rule.startsWith(`topic ${access} aura/aura-01/`)).map((rule) => rule.split(' ')[2])
  expect(topics('write')).toEqual(deviceTopics(DEVICE_ID))
  expect(topics('read')).toEqual(commandTopics(DEVICE_ID))
})
