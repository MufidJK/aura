// The `cooling` message of the simulated device. Its AC sessions are made up, for tests only.
import { beforeEach, expect, test } from 'vitest'
import type { Cooling } from '../src/contract/messages.ts'
import { createMessageParser } from '../src/contract/parse.ts'
import { DeviceSimulator, type Outgoing } from '../tools/device-simulator.ts'

const START = 1798790400_000
const READY = START + 180_000
const MINUTE = 60_000

let device: DeviceSimulator
beforeEach(() => {
  device = new DeviceSimulator('aura-01', () => 0.5)
  device.connect(START)
})

const coolingIn = (messages: Outgoing[]) =>
  messages.filter(({ topic }) => topic.endsWith('/cooling')).map(({ body }) => body as Cooling)

test('a new device has no sessions, and none is running', () => {
  expect(coolingIn(device.connect(START))).toEqual([{ v: 1, on_ts: null, step_min: 5, sessions: [] }])
})

test('a session starts after at least 30 minutes of known "off", and ends with "off"', () => {
  // Nobody knows whether the AC was off before the first command.
  expect(coolingIn(device.pressAcButton('on', READY + 60 * MINUTE).messages)).toEqual([])

  const off = READY + 120 * MINUTE
  expect(coolingIn(device.pressAcButton('off', off).messages)).toEqual([])
  expect(coolingIn(device.pressAcButton('on', off + 29 * MINUTE).messages)).toEqual([])
  device.pressAcButton('off', off + 40 * MINUTE)

  const on = off + 70 * MINUTE
  expect(coolingIn(device.pressAcButton('on', on).messages)).toMatchObject([{ on_ts: on / 1000 }])
  expect(coolingIn(device.connect(on + MINUTE))).toMatchObject([{ on_ts: on / 1000 }])
  expect(coolingIn(device.pressAcButton('off', on + 20 * MINUTE).messages)).toMatchObject([{ on_ts: null }])
})

test('a situation: made-up sessions, and an AC that has been on for some minutes', () => {
  const messages = device.setCooling(3, 20, READY)
  const [cooling] = coolingIn(messages)
  expect(cooling!.on_ts).toBe(READY / 1000 - 20 * 60)
  expect(cooling!.sessions.map((session) => session.length)).toEqual([19, 19, 19])
  expect(cooling!.sessions[2]![0]).toBe(29.5)
  expect(messages.find(({ topic }) => topic.endsWith('/state'))!.body).toMatchObject({ ac: { power: 'on' } })
  // The room is as far as such a session is after 20 minutes.
  expect((device.telemetry(READY).body as { temp_c: number }).temp_c).toBe(cooling!.sessions[2]![4])

  const parse = createMessageParser('aura-01')
  for (const { topic, body } of messages) {
    const bytes = new TextEncoder().encode(JSON.stringify(body))
    expect(parse(topic, bytes)).toMatchObject({ ok: true })
    expect(bytes.byteLength).toBeLessThan(512) // the buffer of the firmware
  }
})
