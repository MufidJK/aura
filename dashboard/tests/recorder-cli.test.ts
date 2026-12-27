// The two commands as a person uses them: `npm run record:room` and `npm run record:ac`.
import { spawn, spawnSync } from 'node:child_process'
import { existsSync, mkdtempSync, readFileSync, readdirSync, rmSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { PassThrough } from 'node:stream'
import { pathToFileURL } from 'node:url'
import { afterEach, beforeEach, describe, expect, test } from 'vitest'
import { REPO_ROOT } from '../tools/room-log.ts'
import { ask } from '../tools/terminal.ts'
import { DEV_DEVICE, DEV_MEMBER, freeBroker, until } from './helpers.ts'

const DASHBOARD = join(import.meta.dirname, '..')
let folder: string
beforeEach(() => {
  folder = mkdtempSync(join(tmpdir(), 'aura-cli-'))
})
afterEach(() => rmSync(folder, { recursive: true, force: true }))

const command = (tool: string, args: string[], env: Record<string, string> = {}) =>
  spawnSync(process.execPath, [`tools/${tool}.ts`, ...args], {
    cwd: DASHBOARD,
    encoding: 'utf8',
    env: { ...process.env, ...env },
    input: '',
  })
const lines = (file: string) => readFileSync(file, 'utf8').trimEnd().split('\n').map((line) => JSON.parse(line))

describe('the password', () => {
  function terminal() {
    const input = Object.assign(new PassThrough(), { isTTY: true, setRawMode: () => {} })
    let shown = ''
    const output = { write: (text: string) => (shown += text) }
    return { input, output, shown: () => shown }
  }

  test('is read without being shown', async () => {
    const { input, output, shown } = terminal()
    const answer = ask(input, output, 'Password: ', true)
    input.write('se cret!X\u007fz\r')
    expect(await answer).toBe('se cret!z')
    expect(shown()).toBe('Password: \n')
  })
  test('while the email is shown as it is typed', async () => {
    const { input, output, shown } = terminal()
    const answer = ask(input, output, 'Email: ', false)
    input.write('a@b.c\r')
    expect(await answer).toBe('a@b.c')
    expect(shown()).toBe('Email: a@b.c\n')
  })
  test('Ctrl+C stops instead of answering', async () => {
    const { input, output } = terminal()
    const answer = ask(input, output, 'Password: ', true)
    input.write('abc\u0003')
    await expect(answer).rejects.toThrow('stopped')
  })
  test('is not asked where it could not be hidden', async () => {
    const { output, shown } = terminal()
    await expect(ask(new PassThrough(), output, 'Password: ', true)).rejects.toThrow(/terminal/)
    expect(shown()).toBe('')
  })
})

describe('record:room refuses to start', () => {
  test('without --out', () => {
    const run = command('record-room', [])
    expect(run.status).toBe(1)
    expect(run.stderr).toContain('--out')
  })
  test('with a folder inside the repository, and does not create it', () => {
    const run = command('record-room', ['--out', 'room-data'])
    expect(run.status).toBe(1)
    expect(run.stderr).toContain('outside the repository')
    expect(existsSync(join(DASHBOARD, 'room-data'))).toBe(false)
  })
  test('with something else on the command line, without repeating it', () => {
    const run = command('record-room', ['--out', folder, 'PASSWORD-SENTINEL'])
    expect(run.status).toBe(1)
    expect(run.stderr + run.stdout).not.toContain('SENTINEL')
  })
  test('with a broker on the internet without encryption', () => {
    const run = command('record-room', ['--out', folder], { VITE_MQTT_URL: 'ws://broker.example.com:8083/mqtt' })
    expect(run.status).toBe(1)
    expect(run.stderr).toContain('wss://')
  })
  test('without a terminal', () => {
    const run = command('record-room', ['--out', folder], { VITE_MQTT_URL: 'ws://127.0.0.1:9' })
    expect(run.status).toBe(1)
    expect(run.stderr).toContain('terminal')
  })
})

test('record:room from the login to Ctrl+C', async () => {
  const broker = await freeBroker()
  const out = join(folder, 'room')
  const device = await (await import('mqtt')).default.connectAsync(`mqtt://127.0.0.1:${broker.mqttPort}`, DEV_DEVICE)
  await device.publishAsync('aura/aura-01/status', '{"v":1,"online":true,"fw":"1","ts":1}', { retain: true, qos: 1 })

  const child = spawn(
    process.execPath,
    ['--import', pathToFileURL(join(import.meta.dirname, 'fake-terminal.mjs')).href, 'tools/record-room.ts', '--out', out],
    { cwd: DASHBOARD, env: { ...process.env, VITE_MQTT_URL: `ws://127.0.0.1:${broker.wsPort}/`, VITE_AURA_DEVICE_ID: 'aura-01' } },
  )
  let printed = ''
  child.stdout.on('data', (data) => (printed += data))
  child.stderr.on('data', (data) => (printed += data))
  const ended = new Promise<number | null>((resolve) => child.on('close', resolve))
  try {
    await until(() => printed.includes('Email: '), 'the email question')
    child.stdin.write(`${DEV_MEMBER.username}\r`)
    await until(() => printed.includes('Password: '), 'the password question')
    child.stdin.write(`${DEV_MEMBER.password}\r`)
    await until(() => printed.includes('only listening'), 'connected')
    await until(() => readdirSync(out).length === 1 && lines(join(out, readdirSync(out)[0]!)).length === 2, 'the status')
    child.stdin.write('STOP\n')
    expect(await ended).toBe(0)
  } finally {
    child.kill()
    device.end(true)
    await broker.close()
  }

  expect(printed).not.toContain(DEV_MEMBER.password)
  const file = join(out, readdirSync(out)[0]!)
  expect(lines(file).map((line) => [line.kind, line.online])).toEqual([
    ['recorder', true],
    ['device', true],
    ['recorder', false],
  ])
  expect(readFileSync(file, 'utf8')).not.toContain(DEV_MEMBER.username)
}, 20_000)

describe('record:ac', () => {
  const day = () => lines(join(folder, readdirSync(folder)[0]!))

  test('adds a time by hand', () => {
    const run = command('record-ac', ['--out', folder, 'on', '0:00'])
    expect(run.stderr).toBe('')
    expect(run.status).toBe(0)
    expect(run.stdout).toContain('AC on')
    expect(day()).toEqual([{ at: expect.stringMatching(/T00:00:00[+-]/), kind: 'ac', power: 'on', source: 'hand' }])
  })
  test('also an off, for an earlier day', () => {
    expect(command('record-ac', ['--out', folder, 'off', '23:30', '--day', '2026-01-31']).status).toBe(0)
    expect(readdirSync(folder)).toEqual(['room-2026-01-31.jsonl'])
    expect(day()[0]).toMatchObject({ power: 'off', source: 'hand' })
  })
  test.each([
    [['on'], /record:ac/],
    [['on', '21:05', 'extra'], /record:ac/],
    [['maybe', '21:05'], /"on" or "off"/],
    [['on', '24:00'], /time/],
  ])('refuses %o and writes nothing', (args, message) => {
    const run = command('record-ac', ['--out', folder, ...args])
    expect(run.status).toBe(1)
    expect(run.stderr).toMatch(message)
    expect(readdirSync(folder)).toEqual([])
  })
  test('refuses a folder that is not there, so that a typing mistake does not lose the time', () => {
    const run = command('record-ac', ['--out', join(folder, 'typo'), 'on', '0:00'])
    expect(run.status).toBe(1)
    expect(existsSync(join(folder, 'typo'))).toBe(false)
  })
  test('refuses a folder inside the repository', () => {
    const run = command('record-ac', ['--out', REPO_ROOT, 'on', '0:00'])
    expect(run.status).toBe(1)
    expect(run.stderr).toContain('outside the repository')
  })
})
