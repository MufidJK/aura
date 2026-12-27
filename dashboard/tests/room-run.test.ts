// The whole room test without the internet: development broker, simulated device, recorder,
// and the scoring of ai/cooling on the recorded files. It needs the Python of ai/cooling
// (its README says how), or AURA_PYTHON. Without it, these tests are skipped.
import { spawn, spawnSync, type ChildProcess } from 'node:child_process'
import { existsSync, mkdtempSync, readFileSync, readdirSync, rmSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { pathToFileURL } from 'node:url'
import { afterEach, beforeEach, describe, expect, test } from 'vitest'
import { createDeviceClient } from '../tools/device-client.ts'
import { DeviceSimulator } from '../tools/device-simulator.ts'
import { REPO_ROOT, type RoomRecord } from '../tools/room-log.ts'
import { startRecorder } from '../tools/room-recorder.ts'
import { DEV_DEVICE, DEV_MEMBER, DEVICE_ID, freeBroker, until } from './helpers.ts'

const DASHBOARD = join(REPO_ROOT, 'dashboard')
const python =
  process.env.AURA_PYTHON ??
  join(REPO_ROOT, '.venv', ...(process.platform === 'win32' ? ['Scripts', 'python.exe'] : ['bin', 'python']))
const canScore = existsSync(python) && spawnSync(python, ['-c', 'import pandas, sklearn']).status === 0

let folder: string
beforeEach(() => {
  folder = mkdtempSync(join(tmpdir(), 'aura-run-'))
})
afterEach(() => rmSync(folder, { recursive: true, force: true }))

function score(data: string): string {
  const out = join(folder, 'report')
  const run = spawnSync(python, ['-m', 'cooling.room_test', '--data', data, '--out', out], {
    cwd: REPO_ROOT,
    encoding: 'utf8',
    env: { ...process.env, PYTHONPATH: join(REPO_ROOT, 'ai', 'cooling', 'src') },
  })
  expect(run.stderr).toBe('')
  return readFileSync(join(out, 'ROOM_TEST_REPORT.md'), 'utf8')
}

const records = (data: string): RoomRecord[] =>
  readdirSync(data).flatMap((name) =>
    readFileSync(join(data, name), 'utf8')
      .trimEnd()
      .split('\n')
      .map((line) => JSON.parse(line) as RoomRecord),
  )

describe.skipIf(!canScore)('the whole room test', () => {
  test('the commands: simulated device with --fast, recorder, and scoring', async () => {
    const broker = await freeBroker()
    const data = join(folder, 'room')
    const children: ChildProcess[] = []
    const start = (args: string[], env: Record<string, string> = {}) => {
      const child = spawn(process.execPath, args, { cwd: DASHBOARD, env: { ...process.env, ...env } })
      children.push(child)
      const output = { text: '' }
      child.stdout!.on('data', (chunk) => (output.text += chunk))
      child.stderr!.on('data', (chunk) => (output.text += chunk))
      return { child, output }
    }
    try {
      start(['tools/fake-device.ts', '--fast', '--port', String(broker.mqttPort), '--password', DEV_DEVICE.password])
      const terminal = pathToFileURL(join(import.meta.dirname, 'fake-terminal.mjs')).href
      const { child, output } = start(['--import', terminal, 'tools/record-room.ts', '--out', data], {
        VITE_MQTT_URL: `ws://127.0.0.1:${broker.wsPort}/`,
        VITE_AURA_DEVICE_ID: DEVICE_ID,
      })
      await until(() => output.text.includes('Email: '), 'the email question')
      child.stdin!.write(`${DEV_MEMBER.username}\r`)
      await until(() => output.text.includes('Password: '), 'the password question')
      child.stdin!.write(`${DEV_MEMBER.password}\r`)
      await until(
        () => existsSync(data) && records(data).filter((r) => r.kind === 'reading').length >= 3,
        'three readings',
        20_000,
      )
      const ended = new Promise((resolve) => child.on('close', resolve))
      child.stdin!.write('STOP\n')
      expect(await ended).toBe(0)
    } finally {
      for (const child of children) child.kill()
      await broker.close()
    }
    expect(score(data)).toContain('Not enough data yet')
  }, 60_000)

  // The clock of the device and of the recorder is made up here, so 25 hours take seconds.
  test('11 evenings in the made-up room, until there is a conclusion', async () => {
    const broker = await freeBroker()
    const data = join(folder, 'room')
    let clock = new Date(2026, 0, 5, 18, 0, 0).getTime()
    let gotReading = () => {}
    let readings = 0

    const simulator = new DeviceSimulator(DEVICE_ID)
    const device = createDeviceClient({
      simulator,
      deviceId: DEVICE_ID,
      host: '127.0.0.1',
      port: broker.mqttPort,
      username: DEV_DEVICE.username,
      password: DEV_DEVICE.password,
      now: () => clock,
    })
    const recorder = startRecorder({
      url: `ws://127.0.0.1:${broker.wsPort}/`,
      deviceId: DEVICE_ID,
      username: DEV_MEMBER.username,
      password: DEV_MEMBER.password,
      out: data,
      now: () => clock,
      onRecord: (record) => {
        if (record.kind !== 'reading') return
        readings += 1
        gotReading()
      },
    })
    try {
      device.connect()
      await until(() => device.isConnected() && recorder.received() > 0, 'connected', 10_000)
      const pass = async (minutes: number) => {
        for (let half = 0; half < minutes * 2; half++) {
          clock += 30_000
          const arrived = new Promise<void>((resolve) => (gotReading = resolve))
          device.send([...simulator.tick(clock), simulator.telemetry(clock)])
          await arrived
        }
      }
      const press = (power: 'on' | 'off') => device.send(simulator.pressAcButton(power, clock).messages)

      // After a start the device does not know the AC: one OFF tells it.
      await pass(5)
      press('off')
      for (let evening = 0; evening < 11; evening++) {
        await pass(60)
        press('on')
        await pass(75)
        press('off')
      }
      await pass(10)
    } finally {
      await recorder.stop()
      device.lose()
      await broker.close()
    }

    expect(readings).toBeGreaterThan(2900)
    const report = score(data)
    expect(report).toContain('AC sessions found: 11, usable: 11, usable after the first 3: 8')
    expect(report).toContain('## What follows')
    expect(report).toContain('not worse than guessing "no change"')
    expect(report).not.toMatch(/\d\d:\d\d/)
  }, 120_000)
})
