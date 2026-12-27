// The made-up room of the simulated device. It is for tests only and says nothing about a
// real room.
import { beforeEach, describe, expect, test } from 'vitest'
import { buildAcSet } from '../src/contract/outgoing.ts'
import { DeviceSimulator } from '../tools/device-simulator.ts'

const START = 1798790400_000
/** After the compressor rest that follows the start. */
const READY = START + 180_000
const MINUTE = 60_000

let device: DeviceSimulator
beforeEach(() => {
  // With 0.5 nothing drifts: only the room itself changes.
  device = new DeviceSimulator('aura-01', () => 0.5)
  device.connect(START)
})

const temperature = (now: number) => (device.telemetry(now).body as { temp_c: number }).temp_c
/** The temperature every 10 minutes, `count` times. */
const every10 = (from: number, count: number) =>
  Array.from({ length: count }, (_, i) => temperature(from + i * 10 * MINUTE))

test('without the AC the room stays at the outside level', () => {
  expect(every10(START, 13)).toEqual(Array(13).fill(29.5))
})

test('with the AC on it falls quickly first, then slowly, and never below the floor', () => {
  temperature(READY)
  device.pressAcButton('on', READY)
  const temps = every10(READY, 4)
  expect(temps[0]).toBe(29.5)
  const drops = temps.slice(1).map((t, i) => temps[i]! - t)
  expect(drops[0]).toBeGreaterThan(1.5)
  expect(drops[1]).toBeLessThan(drops[0]!)
  expect(drops[2]).toBeLessThan(drops[1]!)
  expect(drops[2]).toBeGreaterThan(0)
  expect(temperature(READY + 300 * MINUTE)).toBe(25)
  expect(temperature(READY + 900 * MINUTE)).toBe(25)
})

test('after the AC is off it rises slowly back to the outside level', () => {
  temperature(READY)
  device.pressAcButton('on', READY)
  const off = READY + 120 * MINUTE
  const cold = temperature(off)
  device.pressAcButton('off', off)
  const temps = every10(off, 3)
  expect(temps[0]).toBe(cold)
  expect(temps[1]).toBeGreaterThan(cold)
  expect(temps[2]).toBeGreaterThan(temps[1]!)
  expect(temps[1]! - cold).toBeLessThan(1.5) // slower than it cooled
  expect(temperature(off + 600 * MINUTE)).toBe(29.5)
})

test('the room cools from the press, also without a reading at that moment', () => {
  temperature(START)
  const press = READY + 60 * MINUTE
  device.pressAcButton('on', press)
  expect(temperature(press)).toBe(29.5)
  expect(temperature(press + MINUTE)).toBeLessThan(29.5)
})

test('a command from the network cools the room like the button', () => {
  temperature(READY)
  device.receive('cmd', new TextEncoder().encode(buildAcSet('c-1', 'on')), false, READY)
  expect(temperature(READY + 30 * MINUTE)).toBeLessThan(27)
})

test('the curve depends on the time, not on how often a reading is sent (--fast)', () => {
  const slow = new DeviceSimulator('aura-01', () => 0.5)
  slow.connect(START)
  for (const room of [device, slow]) {
    room.telemetry(READY)
    room.pressAcButton('on', READY)
  }
  for (let s = 3; s <= 600; s += 3) temperature(READY + s * 1000)
  const read = (s: number) => (slow.telemetry(READY + s * 1000).body as { temp_c: number }).temp_c
  for (let s = 15; s < 600; s += 15) read(s)
  expect(temperature(READY + 600_000)).toBe(read(600))
})

describe('small random movement', () => {
  test('it moves, but stays close to the curve', () => {
    let step = 0
    const noisy = new DeviceSimulator('aura-01', () => [0.9, 0.1, 0.8, 0.3, 0.7][step++ % 5]!)
    noisy.connect(START)
    const temps = Array.from({ length: 200 }, () => (noisy.telemetry(START).body as { temp_c: number }).temp_c)
    expect(new Set(temps).size).toBeGreaterThan(1)
    for (const t of temps) expect(Math.abs(t - 29.5)).toBeLessThanOrEqual(0.301)
  })
})
