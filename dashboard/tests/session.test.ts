import mqtt, { type MqttClient } from 'mqtt'
import { afterEach, beforeEach, expect, test } from 'vitest'
import { openMqttTransport } from '../src/connection/mqtt-transport.ts'
import { deviceOnline } from '../src/device/selectors.ts'
import { createSession, type Session } from '../src/session/session.ts'
import type { DevBroker } from '../tools/broker.ts'
import { DeviceSimulator, type Outgoing } from '../tools/device-simulator.ts'
import { DEV_DEVICE, DEV_MEMBER, freeBroker, until } from './helpers.ts'

let broker: DevBroker
let session: Session
let esp: MqttClient | null
const simulator = new DeviceSimulator('aura-01')

beforeEach(async () => {
  broker = await freeBroker()
  esp = null
  const blocked = () => {
    throw new Error('no storage in Node')
  }
  session = createSession({
    brokerUrl: { ok: true, url: `ws://127.0.0.1:${broker.wsPort}/` },
    deviceId: 'aura-01',
    stores: { tab: blocked, device: blocked },
    now: () => Date.now(),
    openTransport: (options, listeners) => openMqttTransport(options, listeners, { reconnectPeriod: 100 }),
    tabs: { tellLogout: () => {}, onLogout: () => () => {} },
    visibility: { isVisible: () => true, onChange: () => () => {} },
  })
  session.start()
})
afterEach(async () => {
  session.stop()
  esp?.end(true)
  await broker.close()
})

const publish = async (messages: Outgoing[]) => {
  for (const { topic, body, qos, retain } of messages) {
    await esp!.publishAsync(topic, JSON.stringify(body), { qos, retain })
  }
}
async function deviceConnects() {
  const will = simulator.will()
  esp = await mqtt.connectAsync(`mqtt://127.0.0.1:${broker.mqttPort}`, {
    ...DEV_DEVICE,
    reconnectPeriod: 0,
    will: { ...will, payload: Buffer.from(JSON.stringify(will.body)) },
  })
  esp.on('error', () => {})
  await publish(simulator.connect(Date.now()))
}
const room = () => {
  const snapshot = session.getSnapshot()
  return snapshot.screen === 'room' ? snapshot : null
}
const online = () => (room() ? deviceOnline(room()!.device) : null)
const login = (password = DEV_MEMBER.password) =>
  session.login({ email: DEV_MEMBER.username, password }, false)

test('from login to a device that goes away and comes back', async () => {
  await deviceConnects()
  login()
  // They arrive one by one, so wait for the last one.
  await until(() => online() === true && room()!.device.config !== null, 'the retained messages')
  expect(room()!.device.ac).not.toBeNull()
  expect(room()!.device.telemetry).toBeNull()

  await publish([simulator.telemetry(Date.now())])
  await until(() => room()!.device.telemetry !== null, 'telemetry')

  esp!.stream.destroy()
  await until(() => online() === false, 'offline by the Last Will')
  await deviceConnects()
  await until(() => online() === true, 'online again')
  expect(room()!.device.rejected).toBe(0)
})

test('a broker restart ends in a connected room again', async () => {
  login()
  await until(() => room()?.connection === 'connected', 'connected')
  const { mqttPort, wsPort } = broker
  await broker.close()
  await until(() => room()?.connection === 'reconnecting', 'reconnecting')
  broker = await freeBroker({ mqttPort, wsPort })
  await until(() => room()?.connection === 'connected', 'connected again')
})

test('a wrong password ends on the login form', async () => {
  login('wrong')
  await until(() => session.getSnapshot().screen === 'login', 'login form')
  await until(() => {
    const s = session.getSnapshot()
    return s.screen === 'login' && s.error === 'refused'
  }, 'refused')
})
