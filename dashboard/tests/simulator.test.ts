import { beforeEach, describe, expect, test } from 'vitest'
import { buildRadarLive } from '../src/contract/outgoing.ts'
import { createMessageParser } from '../src/contract/parse.ts'
import { DeviceSimulator, type Outgoing } from '../tools/device-simulator.ts'

const START = 1798790400_000
const parse = createMessageParser('aura-01')
let device: DeviceSimulator
beforeEach(() => {
  device = new DeviceSimulator('aura-01', () => 0.5)
})

const body = (messages: Outgoing[], topic: string) =>
  messages.find((m) => m.topic === `aura/aura-01/${topic}`)?.body as Record<string, any> | undefined

test('everything it can send fits the contract, and only the five states are retained', () => {
  const all: Outgoing[] = [
    device.will(),
    ...device.connect(START),
    device.telemetry(START),
    ...(['occupied', 'leaving', 'empty', 'unknown'] as const).flatMap((p) => {
      device.setPresence(p)
      return [device.telemetry(START)]
    }),
    ...device.toggleSensorError(START),
    device.telemetry(START),
    ...device.toggleSensorError(START),
    ...device.pressAcButton('on', START + 200_000).messages,
    ...device.pressAcButton('off', START + 202_000).messages,
    ...device.receive('cmd', new TextEncoder().encode(buildRadarLive('c-1')), false, START),
    ...device.tick(START),
    ...device.toggleRadarError(START),
    ...device.tick(START),
    device.telemetry(START),
    ...device.connect(START),
  ]
  for (const message of all) {
    expect(parse(message.topic, JSON.stringify(message.body))).toMatchObject({ ok: true })
  }
  const retained = new Set(all.filter((m) => m.retain).map((m) => m.topic))
  expect(retained).toEqual(
    new Set(['status', 'state', 'config/current', 'radar/setup', 'cooling', 'update'].map((kind) => `aura/aura-01/${kind}`)),
  )
})

test('a connection sends status, state, config, radar setup, cooling, update, and boot only the first time', () => {
  const kinds = (messages: Outgoing[]) => messages.map((m) => m.topic.replace('aura/aura-01/', ''))
  expect(kinds(device.connect(START))).toEqual(['status', 'state', 'config/current', 'radar/setup', 'cooling', 'update', 'event'])
  expect(kinds(device.connect(START))).toEqual(['status', 'state', 'config/current', 'radar/setup', 'cooling', 'update'])
})

describe('AC button', () => {
  test('ON is refused in the 3 minutes after an OFF, and allowed after', () => {
    device.connect(START)
    const off = device.pressAcButton('off', START + 1000)
    expect(body(off.messages, 'state')).toMatchObject({
      ac: { power: 'off', source: 'button' },
      compressor_wait_s: 180,
    })
    const early = device.pressAcButton('on', START + 61_000)
    expect(early).toEqual({ messages: [], refused: 'compressor_wait', waitSeconds: 120 })
    const late = device.pressAcButton('on', START + 181_000)
    expect(body(late.messages, 'state')).toMatchObject({ ac: { power: 'on' }, compressor_wait_s: 0 })
  })
  test('the rest also applies after boot', () => {
    device.connect(START)
    expect(device.pressAcButton('on', START + 1000).waitSeconds).toBe(179)
  })
  test('during the rest the state is sent at most every 5 s, and once more at the end', () => {
    device.connect(START)
    device.pressAcButton('off', START)
    let sent = 0
    for (let s = 1; s <= 200; s++) sent += device.tick(START + s * 1000).length
    expect(sent).toBe(36)
    expect(device.state(START + 200_000).body).toMatchObject({ compressor_wait_s: 0 })
  })
})

test('a sensor error gives null and ok: false, with an event', () => {
  const messages = device.toggleSensorError(START)
  expect(body(messages, 'event')).toMatchObject({ type: 'sensor_error', detail: { sensor: 'room' } })
  expect(device.telemetry(START).body).toMatchObject({ temp_c: null, humidity_pct: null, temp_ok: false })
})

test('the radar follows presence, movement, and distance', () => {
  const radar = () => (device.telemetry(START).body as any).radar
  device.setPresence('occupied')
  device.setMovement('moving')
  device.changeDistance(50)
  expect(radar()).toEqual({ target: 'moving', moving_cm: 230, still_cm: null, ok: true })
  device.changeDistance(10_000)
  expect(radar().moving_cm).toBe(600)
  device.setPresence('empty')
  expect(radar()).toEqual({ target: 'none', moving_cm: null, still_cm: null, ok: true })
})

test('values drift slowly and stay in a normal range', () => {
  const wild = new DeviceSimulator('aura-01', () => 1)
  let last = (wild.telemetry(START).body as any).temp_c
  for (let i = 0; i < 500; i++) {
    const next = (wild.telemetry(START).body as any).temp_c
    expect(Math.abs(next - last)).toBeLessThanOrEqual(0.21)
    last = next
  }
  expect(last).toBeLessThanOrEqual(34)
})
