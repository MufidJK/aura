// From a press to the simulated device and back, over a real broker.
import { afterEach, beforeEach, describe, expect, test } from 'vitest'
import { openMqttTransport } from '../src/connection/mqtt-transport.ts'
import { deviceOnline } from '../src/device/selectors.ts'
import type { RadarFrame } from '../src/radar/types.ts'
import { createSession, type Session } from '../src/session/session.ts'
import { DEV_UPDATE_PASSWORD, type DevBroker } from '../tools/broker.ts'
import { createDeviceClient } from '../tools/device-client.ts'
import { DeviceSimulator } from '../tools/device-simulator.ts'
import { DEV_DEVICE, DEV_MEMBER, DEVICE_ID, freeBroker, pause, until } from './helpers.ts'

let broker: DevBroker
let simulator: DeviceSimulator
let device: ReturnType<typeof createDeviceClient>
let session: Session
/** Moves the clock of the device and of the page, so nobody waits 3 minutes. */
let ahead: number
const now = () => Date.now() + ahead

const newDevice = () => {
  simulator = new DeviceSimulator(DEVICE_ID)
  device = createDeviceClient({ simulator, deviceId: DEVICE_ID, host: '127.0.0.1', port: broker.mqttPort, ...DEV_DEVICE, now })
  device.connect()
}

beforeEach(async () => {
  ahead = 0
  broker = await freeBroker()
  newDevice()
  const blocked = () => {
    throw new Error('no storage in Node')
  }
  session = createSession({
    brokerUrl: { ok: true, url: `ws://127.0.0.1:${broker.wsPort}/` },
    deviceId: DEVICE_ID,
    stores: { tab: blocked, device: blocked },
    now,
    openTransport: (options, listeners) => openMqttTransport(options, listeners, { reconnectPeriod: 100 }),
    tabs: { tellLogout: () => {}, onLogout: () => () => {} },
    visibility: { isVisible: () => true, onChange: () => () => {} },
  })
  session.start()
  session.login({ email: DEV_MEMBER.username, password: DEV_MEMBER.password }, false)
  await ready()
})
afterEach(async () => {
  session.stop()
  device.lose()
  await broker.close()
})

const room = () => {
  const snapshot = session.getSnapshot()
  if (snapshot.screen !== 'room') throw new Error('not in the room')
  return snapshot
}
const ready = () =>
  until(() => {
    const snapshot = session.getSnapshot()
    if (snapshot.screen !== 'room') return false
    return deviceOnline(snapshot.device) === true && snapshot.device.ac !== null && snapshot.device.config !== null
  }, 'an online device')
const phase = () => room().command?.phase
const power = () => room().device.ac?.body.ac.power

describe('AC', () => {
  test('off, refused on, and on after the rest', async () => {
    session.sendAc('off')
    await until(() => phase() === 'accepted', 'off accepted')
    expect(power()).toBe('off')
    expect(room().device.ac?.body.compressor_wait_s).toBe(180)

    session.sendAc('on')
    expect(phase()).toBe('accepted')

    ahead = 180_000
    session.sendAc('on')
    await until(() => phase() === 'accepted' && power() === 'on', 'on accepted')
    expect(room().device.events.filter((event) => event.type === 'ac_changed')).toHaveLength(2)
  })
  test('refused: no code', async () => {
    simulator.toggleCodes()
    session.sendAc('off')
    await until(() => phase() === 'refused', 'refused')
    expect(room().command).toMatchObject({ reason: 'no_code' })
    expect(power()).toBe('unknown')
  })
  test('the connection breaks while the command leaves: unknown, and it never arrives', async () => {
    broker.dropConnections()
    session.sendAc('off')
    expect(phase()).toBe('sending')
    await until(() => phase() === 'unknown', 'unknown')
    await ready()
    await pause(200)
    expect(power()).toBe('unknown')
    expect(simulator.state(now()).body).toMatchObject({ ac: { power: 'unknown' } })
  })
})

describe('settings', () => {
  const inUse = () => room().device.config
  test('a change is saved, and is there again after the device was restarted', async () => {
    session.changeSetting({ field: 'empty_timeout_s', value: 1800 })
    await until(() => room().settings?.phase === 'saved', 'saved')
    expect(simulator.settingsInUse.empty_timeout_s).toBe(1800)

    device.lose()
    await until(() => deviceOnline(room().device) === false, 'offline')
    newDevice()
    expect(simulator.settingsInUse.empty_timeout_s).toBe(900)
    await until(() => simulator.settingsInUse.empty_timeout_s === 1800, 'the retained config')
  })
  test('a change on the device is followed', async () => {
    device.send(simulator.changeSettings({ quiet_mode: true }, now()))
    await until(() => inUse()?.quiet_mode === true, 'the change from outside')
    expect(room().settings).toBeNull()
  })
})

test('an open Radar page gets live data, and the AC command stays out of it', async () => {
  await until(() => session.radar.limits !== null, 'the limits')
  const frames: RadarFrame[] = []
  const leave = session.radar.start((frame) => frames.push(frame))
  await until(() => {
    // The clock of the device, without waiting for real seconds.
    device.send(simulator.tick(now()))
    return frames.length >= 2
  }, 'two frames')
  leave()
  expect(frames[0]).toMatchObject({ ok: true, moveEnergy: { length: 9 }, stillEnergy: { length: 9 } })
  expect(room()).toMatchObject({ command: null, radarRefused: false })
})

test('an update, from the password to the new version', async () => {
  await until(() => room().device.update !== null, 'firmware that can update itself')
  await session.startUpdate('0.3.0', 'wrong')
  await until(() => room().updateRequest?.phase === 'refused', 'a refusal')
  expect(room().updateRequest).toMatchObject({ reason: 'wrong_password' })

  await session.startUpdate('0.3.0', DEV_UPDATE_PASSWORD)
  await until(() => {
    device.send(simulator.tick(now()))
    return room().device.update?.state === 'trial'
  }, 'the trial')
  expect(room()).toMatchObject({ updateRequest: null, command: null, settings: null, device: { firmware: '0.3.0' } })

  ahead += 5 * 60_000
  device.send(simulator.tick(now()))
  await until(() => room().device.update?.state === 'idle', 'the end of the trial')
  expect(room().device.update).toMatchObject({ last: { version: '0.3.0', ok: true } })
})
