// An update of the simulated device. Its rules must be those of firmware/lib/aura_ota/.
import { beforeEach, describe, expect, test } from 'vitest'
import type { UpdateStatus } from '../src/contract/messages.ts'
import { buildAcSet, buildOtaStart, MAX_OUTGOING_BYTES } from '../src/contract/outgoing.ts'
import { createMessageParser } from '../src/contract/parse.ts'
import { proofOf } from '../src/update/proof.ts'
import { DEV_UPDATE_PASSWORD } from '../tools/broker.ts'
import { DeviceSimulator, UPDATE_FAILURES, type Outgoing } from '../tools/device-simulator.ts'
import { DEVICE_ID } from './helpers.ts'

const START = 1798790400_000
const MINUTE = 60_000

let device: DeviceSimulator
let now: number
beforeEach(() => {
  device = new DeviceSimulator(DEVICE_ID, () => 0.5)
  now = START
  device.connect(now)
})

const parse = createMessageParser(DEVICE_ID)
const bodies = (messages: Outgoing[], kind: string) =>
  messages.filter(({ topic }) => topic === `aura/${DEVICE_ID}/${kind}`).map(({ body }) => body)
const updates = (messages: Outgoing[]) => bodies(messages, 'update') as UpdateStatus[]
const command = (text: string) => device.receive('cmd', new TextEncoder().encode(text), false, now)
const ask = async (version: string, password = DEV_UPDATE_PASSWORD, id = 'c-1') => {
  const text = buildOtaStart(id, version, await proofOf(password, DEVICE_ID, version, id))
  expect(text.length).toBeLessThanOrEqual(MAX_OUTGOING_BYTES)
  const answers = command(text)
  return { answers, result: bodies(answers, 'cmd/result')[0] as { ok: boolean; reason?: string; retry_after_s?: number } }
}
/** Every second until the update is over or on trial, and everything that the device sent. */
const run = () => {
  const sent: Outgoing[] = []
  for (let i = 0; i < 30; i++) {
    now += 1000
    sent.push(...device.tick(now))
    const state = updates(sent).at(-1)?.state
    if (state === 'trial' || state === 'idle') break
  }
  for (const { topic, body } of sent) {
    expect(parse(topic, new TextEncoder().encode(JSON.stringify(body)))).toMatchObject({ ok: true })
  }
  return sent
}

describe('an update that works', () => {
  test('download, restart, trial, and after 5 minutes it is installed', async () => {
    const { answers, result } = await ask('0.3.0')
    expect(result).toEqual({ v: 1, id: 'c-1', ok: true })
    expect(updates(answers)).toEqual([{ v: 1, state: 'downloading', version: '0.3.0', progress_pct: 0 }])

    const sent = run()
    expect(updates(sent).map(({ state }) => state)).toEqual([
      ...Array(5).fill('downloading'), 'restarting', 'trial',
    ])
    // It was gone for a moment, came back with the new version, and does not know the AC.
    expect(bodies(sent, 'status')).toMatchObject([{ online: false }, { online: true, fw: '0.3.0' }])
    expect(bodies(sent, 'state').at(-1)).toMatchObject({ ac: { power: 'unknown' }, compressor_wait_s: 180 })

    now += 5 * MINUTE - 1000
    expect(updates(device.tick(now))).toEqual([])
    now += 1000
    expect(updates(device.tick(now))).toEqual([{ v: 1, state: 'idle', last: { version: '0.3.0', ok: true } }])
  })
})

describe('an update that fails', () => {
  test.each(UPDATE_FAILURES)('%s: the old version is back, or never left', async (reason) => {
    device.failNextUpdate(reason)
    await ask('0.3.0')
    run()
    const last = () => updates(device.connect(now)).at(-1)
    if (last()?.state === 'trial') device.tick((now += 1000))
    expect(last()).toEqual({ v: 1, state: 'idle', last: { version: '0.3.0', ok: false, reason } })
    expect(bodies(device.connect(now), 'status')).toMatchObject([{ fw: '0.0.0-sim' }])

    // Only a version that crashed or broke a sensor is remembered, and a repaired one is welcome.
    const remembered = reason === 'crash' || reason === 'sensor_error'
    const again = await ask('0.3.0')
    expect(again.result.reason).toBe(remembered ? 'failed_before' : undefined)
    if (remembered) expect((await ask('0.3.1')).result.ok).toBe(true)
  })
})

describe('refused', () => {
  test('while one is running, and on trial', async () => {
    await ask('0.3.0')
    expect((await ask('0.3.1')).result.reason).toBe('update_running')
    run()
    expect((await ask('0.3.1')).result.reason).toBe('update_trial')
  })
  test('a version that is not newer', async () => {
    expect((await ask('0.0.0')).result.ok).toBe(true)
    run()
    device.tick((now += 5 * MINUTE))
    expect((await ask('0.0.0')).result.reason).toBe('not_newer')
  })
  test('while the AC is on, but not when it is off', async () => {
    now += 3 * MINUTE
    command(buildAcSet('c-0', 'on'))
    expect((await ask('0.3.0')).result.reason).toBe('ac_on')
    now += MINUTE
    command(buildAcSet('c-0', 'off'))
    expect((await ask('0.3.0')).result.ok).toBe(true)
  })
  test('without the password nothing else is told, and the fifth wrong one locks for 15 minutes', async () => {
    now += 3 * MINUTE
    command(buildAcSet('c-0', 'on'))
    for (let i = 0; i < 5; i++) expect((await ask('0.3.0', 'wrong')).result.reason).toBe('wrong_password')
    expect((await ask('0.3.0')).result).toMatchObject({ reason: 'update_locked', retry_after_s: 900 })
    now += 15 * MINUTE
    expect((await ask('0.3.0')).result.reason).toBe('ac_on')
  })
  test('a right password starts the count again', async () => {
    for (let i = 0; i < 4; i++) await ask('0.3.0', 'wrong')
    await ask('0.3.0')
    expect((await ask('0.3.1', 'wrong')).result.reason).toBe('wrong_password')
    expect((await ask('0.3.1')).result.reason).toBe('update_running')
  })
  test('a proof belongs to one version and one command', async () => {
    const proof = await proofOf(DEV_UPDATE_PASSWORD, DEVICE_ID, '0.3.0', 'c-1')
    for (const text of [buildOtaStart('c-2', '0.3.0', proof), buildOtaStart('c-1', '0.3.1', proof)]) {
      expect(bodies(command(text), 'cmd/result')).toMatchObject([{ ok: false, reason: 'wrong_password' }])
    }
  })
  test.each([{ version: '0.3' }, { version: 3 }, { proof: undefined }])('%j is not a command', (change) => {
    const text = JSON.stringify({ ...JSON.parse(buildOtaStart('c-1', '0.3.0', 'x')), ...change })
    expect(bodies(command(text), 'cmd/result')).toMatchObject([{ ok: false, reason: 'invalid' }])
  })
})
