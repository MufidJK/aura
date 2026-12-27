import { createHmac } from 'node:crypto'
import { afterEach, describe, expect, test, vi } from 'vitest'
import * as fx from '../contract/fixtures.ts'
import type { DeviceMessage } from '../contract/messages.ts'
import { initialDeviceState, reduce } from '../device/reduce.ts'
import { proofOf } from './proof.ts'
import { fetchNewestFirmware, newestFirmware, RELEASES_URL } from './releases.ts'
import { followUpdate, giveUpUpdate, lockedSeconds, updateBlock, type UpdateRequest } from './request.ts'
import { isNewer } from './version.ts'

afterEach(() => {
  vi.unstubAllGlobals()
})

describe('isNewer', () => {
  test.each([
    ['0.3.1', '0.3.0'],
    ['0.10.0', '0.9.9'],
    ['1.0.0', '0.99.99'],
    // The build of a developer is older than its release.
    ['0.3.0', '0.3.0-dev'],
    ['0.3.0', '0.0.0-sim'],
  ])('%s is newer than %s, and not the other way around', (a, b) => {
    expect(isNewer(a, b)).toBe(true)
    expect(isNewer(b, a)).toBe(false)
  })
  test.each([
    ['0.3.0', '0.3.0'],
    ['0.3', '0.2.0'],
    ['0.3.0', 'unknown'],
    ['v0.3.0', '0.2.0'],
    ['0.03.0', '0.2.0'],
  ])('%s is not newer than %s', (a, b) => {
    expect(isNewer(a, b)).toBe(false)
  })
})

const release = (version: string, change: object = {}) => ({
  tag_name: `firmware-v${version}`,
  draft: false,
  prerelease: false,
  assets: [{ name: `aura-firmware-${version}.bin` }],
  ...change,
})

describe('the firmware releases on GitHub', () => {
  test('the highest version counts, not the first in the list', () => {
    expect(newestFirmware([release('0.9.0'), release('0.10.0'), release('0.2.0')])).toBe('0.10.0')
  })
  test('releases of the app, drafts, tests, and releases without the file do not count', () => {
    const others = [
      release('9.0.0', { tag_name: 'v9.0.0' }),
      release('9.0.0', { draft: true }),
      release('9.0.0', { prerelease: true }),
      release('9.0.0', { assets: [] }),
      release('9.0.0', { assets: [{ name: 'aura-firmware-8.0.0.bin' }] }),
      release('9.0.0', { tag_name: 'firmware-v9.0.0-dev' }),
    ]
    expect(newestFirmware(others)).toBeNull()
    expect(newestFirmware([...others, release('0.3.0')])).toBe('0.3.0')
    expect(newestFirmware([])).toBeNull()
  })
  test('something else than a list is an error', () => {
    expect(() => newestFirmware({ message: 'API rate limit exceeded' })).toThrow()
  })
  test('asks without cookies, and an error of GitHub is not "no new version"', async () => {
    const fetch = vi.fn().mockResolvedValue(Response.json([release('0.3.0')]))
    vi.stubGlobal('fetch', fetch)
    const { signal } = new AbortController()
    await expect(fetchNewestFirmware(signal)).resolves.toBe('0.3.0')
    expect(fetch).toHaveBeenCalledWith(RELEASES_URL, { signal, credentials: 'omit', referrerPolicy: 'no-referrer' })
    fetch.mockResolvedValue(new Response('[]', { status: 403 }))
    await expect(fetchNewestFirmware(signal)).rejects.toThrow('403')
  })
})

test('the proof is the one of ota_proof.h: HMAC-SHA256 over four lines, in small hex digits', async () => {
  const password = 'example-only-é'
  const proof = await proofOf(password, 'aura-01', '0.3.0', 'c-1')
  expect(proof).toBe(createHmac('sha256', password).update('aura-ota\naura-01\n0.3.0\nc-1').digest('hex'))
  expect(proof).toMatch(/^[0-9a-f]{64}$/)
  await expect(proofOf(password, 'aura-01', '0.3.0', 'c-2')).resolves.not.toBe(proof)
})

const T0 = 1_000_000
const says = (kind: DeviceMessage['kind'], body: object) => ({ kind, body }) as DeviceMessage
const deviceWith = (update: object | null, power: 'on' | 'off' | 'unknown' = 'off') => {
  const messages = [
    says('status', fx.online),
    says('state', { ...fx.state, ac: { ...fx.state.ac, power } }),
    ...(update ? [says('update', update)] : []),
  ]
  return messages.reduce((state, message) => reduce(state, message, T0, false), initialDeviceState)
}
const sending: UpdateRequest = { phase: 'sending', id: 'c-1', version: '0.3.0' }
const accepted: UpdateRequest = { ...sending, phase: 'accepted' }
const unknown: UpdateRequest = { ...sending, phase: 'unknown' }
const locked: UpdateRequest = { ...sending, phase: 'refused', at: T0, reason: 'update_locked', retryAfterS: 900 }

describe('when an update can be asked for', () => {
  test.each([
    ['ready', null, deviceWith(fx.updateIdle), true, null],
    ['AC unknown, as after a restart', null, deviceWith(fx.updateIdle, 'unknown'), true, null],
    ['sending', sending, deviceWith(fx.updateIdle), true, 'waiting'],
    ['accepted', accepted, deviceWith(fx.updateIdle), true, 'waiting'],
    ['no answer', unknown, deviceWith(fx.updateIdle), true, null],
    ['no connection', null, deviceWith(fx.updateIdle), false, 'disconnected'],
    ['nothing known', null, initialDeviceState, true, 'offline'],
    ['firmware without updates', null, deviceWith(null), true, 'old_firmware'],
    ['downloading', null, deviceWith(fx.updateDownloading), true, 'running'],
    ['on trial', null, deviceWith(fx.updateTrial), true, 'running'],
    ['AC on', null, deviceWith(fx.updateIdle, 'on'), true, 'ac_on'],
    ['too many wrong passwords', locked, deviceWith(fx.updateIdle), true, 'locked'],
  ] as const)('%s', (_name, request, device, connected, block) => {
    expect(updateBlock(request, device, connected, T0)).toBe(block)
  })
  test('the lock ends by itself', () => {
    expect(lockedSeconds(locked, T0 + 60_000)).toBe(840)
    expect(lockedSeconds(locked, T0 + 900_000)).toBe(0)
    expect(updateBlock(locked, deviceWith(fx.updateIdle), true, T0 + 900_000)).toBeNull()
  })
})

describe('what the device says about a request', () => {
  const yes = says('cmd/result', { v: 1, id: 'c-1', ok: true })
  const no = says('cmd/result', { v: 1, id: 'c-1', ok: false, reason: 'update_locked', retry_after_s: 900 })
  const follow = (request: UpdateRequest | null, message: DeviceMessage, retained = false) =>
    followUpdate(request, message, retained, T0)

  test('its answer, also a late one, but not the answer to another command', () => {
    expect(follow(sending, yes)).toEqual(accepted)
    expect(follow(unknown, yes)).toEqual(accepted)
    expect(follow(sending, no)).toEqual(locked)
    expect(follow(sending, says('cmd/result', { v: 1, id: 'c-2', ok: true }))).toBe(sending)
    expect(follow(null, yes)).toBeNull()
  })
  test('from the first message about the update, that message tells everything', () => {
    for (const request of [accepted, unknown, locked]) {
      expect(follow(request, says('update', fx.updateDownloading))).toBeNull()
    }
    expect(follow(sending, says('update', fx.updateIdle))).toBe(sending)
  })
  test('after a reconnect, an old message does not answer the question', () => {
    expect(follow(unknown, says('update', fx.updateIdle), true)).toBe(unknown)
    expect(follow(unknown, says('update', fx.updateFailed), true)).toBe(unknown)
    expect(follow(unknown, says('update', fx.updateTrial), true)).toBeNull()
    expect(follow(unknown, says('update', fx.updateInstalled), true)).toBeNull()
  })
  test('without an answer nobody knows, and a refusal stays', () => {
    expect(giveUpUpdate(sending)).toEqual(unknown)
    expect(giveUpUpdate(accepted)).toEqual(unknown)
    expect(giveUpUpdate(locked)).toBe(locked)
    expect(giveUpUpdate(null)).toBeNull()
  })
})
