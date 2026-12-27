import mqtt from 'mqtt'
import { afterAll, beforeAll, describe, expect, test } from 'vitest'
import type { DevBroker } from '../tools/broker.ts'
import { DEV_DEVICE, DEV_MEMBER, freeBroker, pause } from './helpers.ts'

let broker: DevBroker
beforeAll(async () => {
  broker = await freeBroker()
})
afterAll(() => broker.close())

async function client(options: object) {
  const c = await mqtt.connectAsync(`mqtt://127.0.0.1:${broker.mqttPort}`, {
    ...options,
    reconnectPeriod: 0,
  })
  c.on('error', () => {})
  return c
}

/** True when a message that `from` publishes on `topic` reaches a member. */
async function arrives(from: object, topic: string) {
  const listener = await client(DEV_MEMBER)
  const sender = await client(from)
  let seen = false
  listener.on('message', () => (seen = true))
  await listener.subscribeAsync('aura/#')
  sender.publish(topic, 'x')
  await pause(80)
  listener.end(true)
  sender.end(true)
  return seen
}

describe('publish', () => {
  test.each([
    ['aura/aura-01/telemetry', false],
    ['aura/aura-01/status', false],
    ['aura/aura-01/config/current', false],
    ['aura/aura-01/cmd/result', false],
    ['aura/aura-01/radar/live', false],
    ['aura/aura-01/radar/setup', false],
    ['aura/aura-01/cooling', false],
    ['aura/aura-01/update', false],
    ['aura/aura-01/cmd', true],
    ['aura/aura-01/config', true],
  ])('member on %s: %s', async (topic, allowed) => {
    expect(await arrives(DEV_MEMBER, topic)).toBe(allowed)
  })
  test.each([
    ['aura/aura-01/telemetry', true],
    ['aura/aura-01/radar/live', true],
    ['aura/aura-01/radar/setup', true],
    ['aura/aura-01/cooling', true],
    ['aura/aura-01/update', true],
    ['aura/aura-01/cmd', false],
    ['aura/aura-02/telemetry', false],
    ['aura/aura-02/radar/live', false],
  ])('device on %s: %s', async (topic, allowed) => {
    expect(await arrives(DEV_DEVICE, topic)).toBe(allowed)
  })
})

describe('subscribe', () => {
  const granted = async (who: object, filter: string) => {
    const c = await client(who)
    try {
      const [grant] = await c.subscribeAsync(filter)
      return grant !== undefined && grant.qos < 128
    } catch {
      return false
    } finally {
      c.end(true)
    }
  }
  test.each([
    ['aura/#', true],
    ['aura/aura-01/telemetry', true],
    ['#', false],
    ['+/aura-01/telemetry', false],
    ['$SYS/#', false],
  ])('member on %s: %s', async (filter, allowed) => {
    expect(await granted(DEV_MEMBER, filter)).toBe(allowed)
  })
  test.each([
    ['aura/aura-01/cmd', true],
    ['aura/aura-01/config', true],
    ['aura/aura-02/cmd', false],
    ['aura/#', false],
  ])('device on %s: %s', async (filter, allowed) => {
    expect(await granted(DEV_DEVICE, filter)).toBe(allowed)
  })
})

test('anonymous clients are refused', async () => {
  await expect(client({})).rejects.toThrow()
})
