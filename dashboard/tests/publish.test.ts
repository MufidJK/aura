// The most important rule of the dashboard: a command never reaches the device later than the
// moment of the press because our code kept it and sent it again. Real broker, real client.
import mqtt from 'mqtt'
import { afterEach, beforeEach, describe, expect, test } from 'vitest'
import { buildAcSet, buildConfig, buildRadarLive } from '../src/contract/outgoing.ts'
import type { DevBroker } from '../tools/broker.ts'
import { DEV_DEVICE, DEV_MEMBER, freeBroker, pause, until, watch } from './helpers.ts'

let broker: DevBroker
let cleanup: (() => unknown)[]
beforeEach(async () => {
  broker = await freeBroker()
  cleanup = [() => broker.close()]
})
afterEach(async () => {
  for (const step of cleanup.reverse()) await step()
})

/** A client that writes down everything that arrives on the two topics of the device. */
async function listen(account: object = DEV_DEVICE) {
  const received: { topic: string; payload: string; retained: boolean }[] = []
  const client = await mqtt.connectAsync(`mqtt://127.0.0.1:${broker.mqttPort}`, { ...account, reconnectPeriod: 0 })
  client.on('error', () => {})
  client.on('message', (topic, payload, packet) =>
    received.push({ topic, payload: payload.toString(), retained: packet.retain }),
  )
  cleanup.push(() => client.end(true))
  await client.subscribeAsync(['aura/aura-01/cmd', 'aura/aura-01/config'], { qos: 1 })
  return received
}
async function connected() {
  const dashboard = watch(broker.wsPort)
  cleanup.push(() => dashboard.transport.disconnect())
  await until(() => dashboard.last() === 'connected', 'connected')
  return dashboard
}

const cases = [
  ['cmd', buildAcSet('c-1', 'on'), buildAcSet('c-2', 'off')],
  ['config', buildConfig({ empty_off: true, empty_timeout_s: 900, quiet_mode: true }), buildConfig({ empty_off: false, empty_timeout_s: 300, quiet_mode: false })],
  ['cmd', buildRadarLive('c-3'), buildRadarLive('c-4')],
] as const

describe.each(cases)('%s: %s', (kind, first, second) => {
  // The second message proves that the way to the device works again, so "nothing" means something.
  const onlyTheSecondArrives = async (
    dashboard: Awaited<ReturnType<typeof connected>>,
    received: Awaited<ReturnType<typeof listen>>,
  ) => {
    await until(() => dashboard.last() === 'connected', 'connected again')
    await pause(150)
    expect(dashboard.transport.publish(kind, second)).not.toBeNull()
    await until(() => received.length > 0, 'the second message')
    await pause(100)
    expect(received.map((message) => message.payload)).toEqual([second])
  }

  test('one publish is one message', async () => {
    const received = await listen()
    const dashboard = await connected()
    expect(dashboard.transport.publish(kind, first)).not.toBeNull()
    await until(() => received.length > 0, 'the message')
    await pause(150)
    expect(received).toHaveLength(1)
    expect(received[0]).toMatchObject({ topic: `aura/aura-01/${kind}`, payload: first })
  })

  test('while disconnected: told at once, and never sent, also not after the reconnect', async () => {
    const received = await listen()
    const dashboard = await connected()
    broker.dropConnections()
    await until(() => dashboard.last() === 'reconnecting', 'reconnecting')
    expect(dashboard.transport.publish(kind, first)).toBeNull()
    await onlyTheSecondArrives(dashboard, received)
  })

  test('in the moment the socket breaks: sent, but never sent again after the reconnect', async () => {
    const received = await listen()
    const dashboard = await connected()
    broker.dropConnections()
    expect(dashboard.last()).toBe('connected')
    expect(dashboard.transport.publish(kind, first)).not.toBeNull()
    await until(() => dashboard.last() === 'reconnecting', 'reconnecting')
    await onlyTheSecondArrives(dashboard, received)
  })
})

test('a withdrawn message is not sent again, and withdrawing twice or late is harmless', async () => {
  const received = await listen()
  const dashboard = await connected()
  broker.dropConnections()
  const sent = dashboard.transport.publish('cmd', buildAcSet('c-1', 'on'))!
  sent.withdraw()
  await until(() => dashboard.last() === 'reconnecting', 'reconnecting')
  await until(() => dashboard.last() === 'connected', 'connected again')
  const next = dashboard.transport.publish('cmd', buildAcSet('c-2', 'off'))!
  sent.withdraw()
  await until(() => received.length > 0, 'the second command')
  next.withdraw()
  expect(received.map((message) => JSON.parse(message.payload).id)).toEqual(['c-2'])
})

test('cmd is not retained and config is: a client that comes later gets only the config', async () => {
  const early = await listen()
  const dashboard = await connected()
  dashboard.transport.publish('cmd', cases[0][1])
  dashboard.transport.publish('config', cases[1][1])
  await until(() => early.length === 2, 'both messages')
  expect(early.every((message) => !message.retained)).toBe(true)

  const late = await listen(DEV_MEMBER)
  await until(() => late.length > 0, 'the retained config')
  await pause(100)
  expect(late).toEqual([{ topic: 'aura/aura-01/config', payload: cases[1][1], retained: true }])
})

test('before the first connection and after disconnect nothing is sent', async () => {
  const received = await listen()
  const dashboard = watch(broker.wsPort)
  expect(dashboard.transport.publish('cmd', cases[0][1])).toBeNull()
  await until(() => dashboard.last() === 'connected', 'connected')
  dashboard.transport.disconnect()
  expect(dashboard.transport.publish('cmd', cases[0][1])).toBeNull()
  await pause(150)
  expect(received).toEqual([])
})

test('disconnect with a message on its way leaves nothing behind (React strict mode)', async () => {
  const received = await listen()
  const first = await connected()
  broker.dropConnections()
  first.transport.publish('cmd', cases[0][1])
  first.transport.disconnect()
  const second = await connected()
  await pause(300)
  expect(first.states.at(-1)).toBe('closed')
  expect(second.states).toEqual(['connecting', 'connected'])
  expect(received).toEqual([])
})
