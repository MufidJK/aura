import { cleanup, render, screen, waitFor, within } from '@testing-library/react'
import userEvent from '@testing-library/user-event'
import { afterEach, beforeEach, describe, expect, test, vi } from 'vitest'
import * as fx from '../contract/fixtures.ts'
import type { DeviceMessage } from '../contract/messages.ts'
import { initialDeviceState, reduce } from '../device/reduce.ts'
import type { UpdateRequest } from '../update/request.ts'
import { UpdateSection } from './update-section.tsx'

const T0 = 1_000_000
const github = vi.fn()
beforeEach(() => {
  github.mockImplementation(async () => Response.json([release('0.3.0')]))
  vi.stubGlobal('fetch', github)
})
afterEach(() => {
  cleanup()
  github.mockReset()
  vi.unstubAllGlobals()
})

const release = (version: string) => ({
  tag_name: `firmware-v${version}`,
  draft: false,
  prerelease: false,
  assets: [{ name: `aura-firmware-${version}.bin` }],
})

interface Look {
  update?: object
  fw?: string
  power?: 'on' | 'off'
  request?: UpdateRequest | null
  connected?: boolean
  now?: number
}

function show(first: Look = {}) {
  const onUpdate = vi.fn()
  const view = ({ update = fx.updateIdle, fw = '0.2.0', power = 'off', request = null, connected = true, now = T0 }: Look) => {
    const messages = [
      { kind: 'status', body: { ...fx.online, fw } },
      { kind: 'state', body: { ...fx.state, ac: { ...fx.state.ac, power } } },
      { kind: 'update', body: update },
    ] as DeviceMessage[]
    const device = messages.reduce((state, message) => reduce(state, message, T0, false), initialDeviceState)
    return <UpdateSection device={device} request={request} connected={connected} now={now} onUpdate={onUpdate} />
  }
  const { rerender } = render(view(first))
  return { onUpdate, update: (next: Look) => rerender(view({ ...first, ...next })) }
}

const section = () => within(screen.getByRole('region', { name: 'Update firmware' }))
const password = () => section().findByLabelText<HTMLInputElement>('Kata sandi update')
const button = () => section().getByRole('button')
const locked = () => button().getAttribute('aria-disabled') === 'true'

test('a new version: the password goes out once, and the field is empty again', async () => {
  const { onUpdate } = show()
  await userEvent.type(await password(), 'example-only')
  expect(section().getByText('Versi 0.3.0 tersedia.')).toBeTruthy()
  // The value of a field is not in the page, where a script or an extension could read it.
  expect(document.body.innerHTML).not.toContain('example-only')
  await userEvent.click(section().getByRole('button', { name: 'Pasang versi 0.3.0' }))
  expect(onUpdate.mock.calls).toEqual([['0.3.0', 'example-only']])
  expect((await password()).value).toBe('')
  expect((await password()).type).toBe('password')
})

test('without a password nothing is sent, and the field gets the focus', async () => {
  const { onUpdate } = show()
  await password()
  await userEvent.click(button())
  expect(onUpdate).not.toHaveBeenCalled()
  expect(section().getByText('Isi kata sandi update dulu.')).toBeTruthy()
  expect(document.activeElement).toBe(await password())
})

describe('nothing to install', () => {
  test.each(['0.3.0', '0.3.1'])('the device already has %s', async (fw) => {
    show({ fw })
    expect(await section().findByText('Belum ada versi baru.')).toBeTruthy()
    expect(section().queryByRole('button')).toBeNull()
  })
  test('GitHub does not answer: it says so, and asks again only on a press', async () => {
    github.mockRejectedValueOnce(new TypeError('Failed to fetch'))
    show()
    expect(await section().findByText(/^Versi baru tidak bisa dicek\./)).toBeTruthy()
    expect(github).toHaveBeenCalledTimes(1)
    await userEvent.click(section().getByRole('button', { name: 'Cek lagi' }))
    expect(await section().findByText('Versi 0.3.0 tersedia.')).toBeTruthy()
    expect(github).toHaveBeenCalledTimes(2)
  })
  test('a page without https cannot calculate the proof', async () => {
    vi.stubGlobal('crypto', {})
    show()
    expect(await section().findByText(/^Untuk update, buka AURA lewat alamat https/)).toBeTruthy()
    expect(section().queryByRole('button')).toBeNull()
  })
})

describe('locked, with the reason', () => {
  const ask = { id: 'c-1', version: '0.3.0' }
  test.each<[string, Look, RegExp]>([
    ['the AC is on', { power: 'on' }, /^Matikan AC dulu\./],
    ['no connection', { connected: false }, /^Update bisa dimulai kalau alat online\./],
    ['sending', { request: { ...ask, phase: 'sending' } }, /^Mengirim$/],
    [
      'too many wrong passwords',
      { request: { ...ask, phase: 'refused', at: T0, reason: 'update_locked', retryAfterS: 900 } },
      /^Update ditolak: kata sandi update salah 5 kali\. Coba lagi dalam 15:00\.$/,
    ],
  ])('%s', async (_name, look, words) => {
    const { onUpdate } = show(look)
    await userEvent.type(await password(), 'example-only{Enter}')
    expect(locked()).toBe(true)
    expect(section().getByText(words)).toBeTruthy()
    expect(onUpdate).not.toHaveBeenCalled()
  })
  test.each<[string, UpdateRequest, RegExp]>([
    ['a wrong password', { ...ask, phase: 'refused', at: T0, reason: 'wrong_password', retryAfterS: 0 }, /^Update ditolak: kata sandi update salah\.$/],
    ['no answer', { ...ask, phase: 'unknown' }, /^Alat belum menjawab\./],
    ['not sent', { phase: 'not_sent', version: '0.3.0' }, /^Update tidak dimulai/],
  ])('%s: another try is possible', async (_name, request, words) => {
    show({ request })
    await password()
    expect(locked()).toBe(false)
    expect(section().getByText(words)).toBeTruthy()
  })
})

describe('what the device says', () => {
  test.each([
    [fx.updateDownloading, 'Mengunduh versi 0.3.0, 40%. Alat tetap bekerja.'],
    [fx.updateRestarting, 'Alat restart untuk memasang versi 0.3.0.'],
    [fx.updateTrial, /^Versi 0\.3\.0 dicoba selama 5 menit\./],
  ])('while it runs there is only the progress: %j', async (update, words) => {
    show({ update })
    expect(section().getByText(words)).toBeTruthy()
    await waitFor(() => expect(github).toHaveBeenCalled())
    expect(section().queryByRole('button')).toBeNull()
  })
  test.each([
    [fx.updateInstalled, 'Versi 0.3.0 terpasang.'],
    [fx.updateFailed, 'Versi 0.3.0 tidak jadi dipasang: alat restart sendiri. Alat memakai versi sebelumnya.'],
    [
      { ...fx.updateFailed, last: { version: '0.3.0', ok: false, reason: 'new_reason' } },
      'Versi 0.3.0 tidak jadi dipasang: alasannya belum dikenal. Alat memakai versi sebelumnya.',
    ],
  ])('the result of the last one: %j', async (update, words) => {
    show({ update })
    expect(await section().findByText(words)).toBeTruthy()
  })
})
