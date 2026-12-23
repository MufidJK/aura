import mqtt, { type MqttClient } from 'mqtt'
import { afterEach, beforeEach, expect, test } from 'vitest'
import type { DevBroker } from '../tools/broker.ts'
import { DEV_DEVICE, freeBroker, pause, until, watch } from './helpers.ts'

let broker: DevBroker
let cleanup: (() => unknown)[]

beforeEach(async () => {
  broker = await freeBroker()
  cleanup = [() => broker.close()]
})
afterEach(async () => {
  for (const step of cleanup.reverse()) await step()
})

function connect(password?: string) {
  const dashboard = watch(broker.wsPort, password)
  cleanup.push(() => dashboard.transport.disconnect())
  return dashboard
}

async function device(): Promise<MqttClient> {
  const client = await mqtt.connectAsync(`mqtt://127.0.0.1:${broker.mqttPort}`, {
    ...DEV_DEVICE,
    reconnectPeriod: 0,
    will: {
      topic: 'aura/aura-01/status',
      payload: Buffer.from('{"v":1,"online":false}'),
      qos: 1,
      retain: true,
    },
  })
  client.on('error', () => {})
  cleanup.push(() => client.end(true))
  return client
}

test('right login: connecting, then connected', async () => {
  const dashboard = connect()
  await until(() => dashboard.last() === 'connected', 'connected')
  expect(dashboard.states).toEqual(['connecting', 'connected'])
})

test('wrong login: refused, and not tried again', async () => {
  const dashboard = connect('wrong')
  await until(() => dashboard.last() === 'refused', 'refused')
  await pause(400)
  expect(dashboard.states).toEqual(['connecting', 'refused'])
  expect(broker.connectionAttempts()).toBe(1)
})

test('retained messages arrive first and are marked, live ones are not', async () => {
  const esp = await device()
  await esp.publishAsync('aura/aura-01/status', '{"v":1,"online":true}', { qos: 1, retain: true })
  const dashboard = connect()
  await until(() => dashboard.messages.length === 1, 'the retained status')
  await esp.publishAsync('aura/aura-01/telemetry', '{"v":1}')
  await until(() => dashboard.messages.length === 2, 'the telemetry')
  expect(dashboard.messages).toEqual([
    { topic: 'aura/aura-01/status', body: { v: 1, online: true }, retained: true },
    { topic: 'aura/aura-01/telemetry', body: { v: 1 }, retained: false },
  ])
})

test('the Last Will arrives when the device disappears', async () => {
  const esp = await device()
  const dashboard = connect()
  await until(() => dashboard.last() === 'connected', 'connected')
  await pause(50)
  esp.stream.destroy()
  await until(() => dashboard.messages.length === 1, 'the Last Will')
  expect(dashboard.messages[0]?.body).toEqual({ v: 1, online: false })
})

test('reconnects after the broker was down, and still receives messages', async () => {
  const dashboard = connect()
  await until(() => dashboard.last() === 'connected', 'connected')
  const { mqttPort, wsPort } = broker
  await broker.close()
  await until(() => dashboard.last() === 'reconnecting', 'reconnecting')
  await pause(250)
  expect(dashboard.states).toEqual(['connecting', 'connected', 'reconnecting'])

  broker = await freeBroker({ mqttPort, wsPort })
  await until(() => dashboard.last() === 'connected', 'connected again')
  const esp = await device()
  await esp.publishAsync('aura/aura-01/telemetry', '{"v":1}', { qos: 1 })
  await until(() => dashboard.messages.length === 1, 'a message after the reconnect')
})

test('no broker: unreachable, and connected as soon as it is there', async () => {
  const { mqttPort, wsPort } = broker
  await broker.close()
  const dashboard = watch(wsPort)
  cleanup.push(() => dashboard.transport.disconnect())
  await until(() => dashboard.last() === 'unreachable', 'unreachable')
  await pause(250)
  expect(dashboard.states).toEqual(['connecting', 'unreachable'])
  broker = await freeBroker({ mqttPort, wsPort })
  await until(() => dashboard.last() === 'connected', 'connected')
})

test('an account that is removed while connected ends as refused', async () => {
  const dashboard = connect()
  await until(() => dashboard.last() === 'connected', 'connected')
  broker.setMemberPassword('changed')
  broker.dropConnections()
  await until(() => dashboard.last() === 'refused', 'refused')
})

test('disconnect is final: closed once, no message, no new connection', async () => {
  const esp = await device()
  const dashboard = connect()
  await until(() => dashboard.last() === 'connected', 'connected')
  const attempts = broker.connectionAttempts()
  dashboard.transport.disconnect()
  dashboard.transport.disconnect()
  await esp.publishAsync('aura/aura-01/telemetry', '{"v":1}', { qos: 1 })
  await until(() => broker.memberCount() === 0, 'the broker sees the member leave')
  await pause(300)
  expect(dashboard.states).toEqual(['connecting', 'connected', 'closed'])
  expect(dashboard.messages).toEqual([])
  expect(broker.connectionAttempts()).toBe(attempts)
})

test('disconnect before the socket is open leaves nothing behind (React strict mode)', async () => {
  const first = connect()
  first.transport.disconnect()
  const second = connect()
  await until(() => second.last() === 'connected', 'connected')
  await pause(300)
  expect(first.states).toEqual(['connecting', 'closed'])
  expect(broker.memberCount()).toBe(1)
})
