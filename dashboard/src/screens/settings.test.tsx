import { cleanup, render, screen, waitFor, within } from '@testing-library/react'
import userEvent from '@testing-library/user-event'
import { afterEach, describe, expect, test, vi } from 'vitest'
import * as fx from '../contract/fixtures.ts'
import type { DeviceMessage } from '../contract/messages.ts'
import { initialDeviceState, reduce, type DeviceState } from '../device/reduce.ts'
import type { SettingsChange } from '../device/settings.ts'
import type { Page } from '../navigation.ts'
import type { RoomConnection } from '../session/session.ts'
import type { Theme } from '../theme.ts'
import { testChat } from '../ask/test-chat.ts'
import { SignedInScreen } from './signed-in.tsx'

afterEach(cleanup)

const T0 = new Date(2026, 11, 23, 9, 12).getTime()
type Step = [DeviceMessage['kind'], object]
const online: Step = ['status', fx.online]
const config = (change: object = {}): Step => ['config/current', { ...fx.currentConfig, ...change }]
const play = (steps: Step[]) =>
  steps.reduce<DeviceState>(
    (state, [kind, body]) => reduce(state, { kind, body } as DeviceMessage, T0, false),
    initialDeviceState,
  )

interface Look {
  steps?: Step[]
  settings?: SettingsChange | null
  connection?: RoomConnection
  theme?: Theme
  now?: number
  page?: Page
}

function show(first: Look = {}) {
  const calls = { onSetting: vi.fn(), onTheme: vi.fn(), onLanguage: vi.fn(), onLogout: vi.fn() }
  const view = ({ steps = [online, config()], settings = null, connection = 'connected', theme = 'system', now = T0, page = 'settings' }: Look) => (
    <SignedInScreen
      page={page}
      deviceId="aura-01"
      connection={connection}
      connectedAt={T0}
      device={play(steps)}
      email="member@example.com"
      command={null}
      settings={settings}
      radar={{ limits: null, past: () => [], start: () => () => {} }}
      radarRefused={false}
      chat={testChat()}
      updateRequest={null}
      onUpdate={() => {}}
      theme={theme}
      language="id"
      now={now}
      onAc={() => {}}
      {...calls}
    />
  )
  const { rerender } = render(view(first))
  return { ...calls, update: (next: Look) => rerender(view({ ...first, ...next })) }
}

const region = (name: string) => within(screen.getByRole('region', { name }))
const automatic = () => screen.getByRole('switch', { name: 'Matikan AC otomatis' })
const quiet = () => screen.getByRole('switch', { name: 'Mode senyap' })
const timeout = () => screen.getByRole<HTMLSelectElement>('combobox', { name: 'Matikan AC setelah kamar kosong selama' })
const locked = () => [automatic(), timeout(), quiet()].map((control) => control.getAttribute('aria-disabled') === 'true')
const status = () => screen.getByRole('region', { name: 'Alat' }).querySelector('p')!.textContent
const change = (phase: 'saving' | 'refused' | 'unknown'): SettingsChange => ({
  phase,
  field: 'quiet_mode',
  requested: { empty_off: true, empty_timeout_s: 900, quiet_mode: true },
})

describe('Alat', () => {
  test('shows the settings in use, for everybody', () => {
    show()
    expect(automatic().getAttribute('aria-checked')).toBe('true')
    expect(quiet().getAttribute('aria-checked')).toBe('false')
    expect(timeout().selectedOptions[0]?.textContent).toBe('15 menit')
    expect([...timeout().options].map((option) => option.textContent)).toEqual([
      '5 menit', '10 menit', '15 menit', '30 menit', '1 jam', '2 jam',
    ])
    expect(status()).toBe('Berlaku untuk semua anggota.')
    expect(locked()).toEqual([false, false, false])
  })
  test('a change asks for one setting, and the control waits for the device', async () => {
    const { onSetting } = show()
    await userEvent.click(quiet())
    await userEvent.click(screen.getByText('Matikan AC otomatis'))
    await userEvent.selectOptions(timeout(), '30 menit')
    expect(onSetting.mock.calls).toEqual([
      [{ field: 'quiet_mode', value: true }],
      [{ field: 'empty_off', value: false }],
      [{ field: 'empty_timeout_s', value: 1800 }],
    ])
    expect(quiet().getAttribute('aria-checked')).toBe('false')
    expect(timeout().value).toBe('900')
  })
  test('while saving: the new choice, "Menyimpan", and everything locked', async () => {
    const { onSetting } = show({ settings: change('saving') })
    expect(quiet().getAttribute('aria-checked')).toBe('true')
    expect(status()).toBe('Menyimpan')
    expect(locked()).toEqual([true, true, true])
    await userEvent.click(quiet())
    await userEvent.click(automatic())
    await userEvent.selectOptions(timeout(), '30 menit')
    expect(onSetting).not.toHaveBeenCalled()
  })
  test('saved: for 30 s, also in the live region', () => {
    const { update } = show({ settings: { ...change('saving'), phase: 'saved', at: T0 } })
    expect(status()).toBe('Tersimpan di alat. Berlaku untuk semua anggota.')
    expect(screen.getByRole('status').textContent).toContain('Tersimpan di alat.')
    update({ now: T0 + 30_000 })
    expect(status()).toBe('Berlaku untuk semua anggota.')
  })
  test.each([
    ['refused', 'Setelan ditolak alat. Yang tampil adalah setelan yang dipakai alat.'],
    ['unknown', 'Alat belum menjawab. Yang tampil adalah setelan yang dipakai alat.'],
  ] as const)('%s: the words, and the setting in use', (phase, words) => {
    show({ settings: change(phase) })
    expect(status()).toBe(words)
    expect(quiet().getAttribute('aria-checked')).toBe('false')
    expect(locked()).toEqual([false, false, false])
  })
  test('a change from outside is followed while the page is open', () => {
    const { update } = show()
    update({ steps: [online, config({ empty_off: false, empty_timeout_s: 3600, quiet_mode: true })] })
    expect(automatic().getAttribute('aria-checked')).toBe('false')
    expect(quiet().getAttribute('aria-checked')).toBe('true')
    expect(timeout().selectedOptions[0]?.textContent).toBe('1 jam')
    expect(locked()).toEqual([false, true, false])
  })
  test('offline or disconnected: locked, and it says when it works', () => {
    show({ steps: [online, config(), ['status', fx.offline]] })
    expect(status()).toBe('Setelan bisa diubah kalau alat online.')
    expect(locked()).toEqual([true, true, true])
    cleanup()
    show({ connection: 'reconnecting' })
    expect(status()).toBe('Setelan bisa diubah kalau alat online.')
  })
  test('before the settings are known: no controls', () => {
    show({ steps: [online] })
    expect(status()).toBe('Menunggu setelan dari alat')
    expect(screen.queryAllByRole('switch')).toEqual([])
    expect(screen.queryByRole('combobox')).toBeNull()
  })
  test('a time from the serial console inside the limits is one more option', () => {
    show({ steps: [online, config({ empty_timeout_s: 420 })] })
    expect(timeout().selectedOptions[0]?.textContent).toBe('7 menit')
    expect(timeout().options).toHaveLength(7)
    expect(locked()).toEqual([false, false, false])
  })
  test.each([true, false])('a time outside the limits goes first (automatic off: %s)', async (empty_off) => {
    const { onSetting } = show({ steps: [online, config({ empty_timeout_s: 120, empty_off })] })
    expect(timeout().selectedOptions[0]?.textContent).toBe('2 menit')
    expect(screen.getByText('Lama tunggu sekarang di luar batas aplikasi. Pilih lama tunggu dulu.')).toBeTruthy()
    expect(locked()).toEqual([true, false, true])
    await userEvent.selectOptions(timeout(), '5 menit')
    expect(onSetting).toHaveBeenCalledExactlyOnceWith({ field: 'empty_timeout_s', value: 300 })
  })
})

describe('Tampilan', () => {
  test('three choices, one of them checked', async () => {
    const { onTheme } = show({ theme: 'dark' })
    const choices = region('Tampilan').getAllByRole('radio')
    expect(choices.map((choice) => [choice.textContent, choice.getAttribute('aria-checked')])).toEqual([
      ['Ikuti perangkat', 'false'],
      ['Terang', 'false'],
      ['Gelap', 'true'],
    ])
    await userEvent.click(choices[1]!)
    expect(onTheme).toHaveBeenCalledExactlyOnceWith('light')
  })
  test('each choice has its own icon, and the name stays the word', () => {
    show()
    const icons = [
      ['Ikuti perangkat', 'lucide-monitor-smartphone'],
      ['Terang', 'lucide-sun'],
      ['Gelap', 'lucide-moon'],
    ] as const
    for (const [name, icon] of icons) {
      const drawn = screen.getByRole('radio', { name }).querySelectorAll('svg')
      expect(drawn).toHaveLength(1)
      expect(drawn[0]!.classList.contains(icon)).toBe(true)
      expect(drawn[0]!.getAttribute('aria-hidden')).toBe('true')
    }
  })
  test('works with the arrow keys', async () => {
    const { onTheme } = show({ theme: 'light' })
    screen.getByRole('radio', { name: 'Terang' }).focus()
    // Radix moves the focus a moment later, so the key is still down then, like a finger.
    await userEvent.keyboard('{ArrowRight>}')
    await waitFor(() => expect(onTheme).toHaveBeenCalledWith('dark'))
  })
})

describe('Bahasa', () => {
  test('directly under Tampilan, with each language in its own name and no icon', async () => {
    const { onLanguage } = show()
    const titles = screen.getAllByRole('heading', { level: 2 }).map((title) => title.textContent)
    expect(titles.indexOf('Bahasa')).toBe(titles.indexOf('Tampilan') + 1)
    expect(region('Bahasa').getByText('Hanya untuk perangkat ini.')).toBeTruthy()
    const choices = region('Bahasa').getAllByRole('radio')
    expect(choices.map((choice) => [choice.textContent, choice.getAttribute('lang'), choice.getAttribute('aria-checked')])).toEqual([
      ['Bahasa Indonesia', 'id', 'true'],
      ['English', 'en', 'false'],
    ])
    expect(choices.flatMap((choice) => [...choice.querySelectorAll('svg')])).toEqual([])
    await userEvent.click(choices[1]!)
    expect(onLanguage).toHaveBeenCalledExactlyOnceWith('en')
  })
})

describe('Info alat', () => {
  const info = () =>
    [...screen.getByRole('region', { name: 'Info alat' }).querySelectorAll('dd')].map((value) => value.textContent)
  test('what is known', () => {
    show({ steps: [online, ['telemetry', { ...fx.telemetry, ts: T0 / 1000 }], ['status', fx.offline]] })
    expect(info()).toEqual(['aura-01', '0.1.0', '09.12'])
  })
  test('what is not known yet', () => {
    show({ steps: [] })
    expect(info()).toEqual(['aura-01', 'Belum diketahui', 'Belum diketahui'])
  })
})

test('Akun: the email, and log out', async () => {
  const { onLogout } = show()
  expect(region('Akun').getByText('member@example.com')).toBeTruthy()
  await userEvent.click(region('Akun').getByRole('button', { name: 'Keluar' }))
  expect(onLogout).toHaveBeenCalledOnce()
})

describe('pages', () => {
  test('one h1, and it has the focus when the page changes', () => {
    const { update } = show({ page: 'room' })
    expect(document.activeElement).toBe(screen.getByRole('heading', { level: 1, name: 'AURA' }))
    update({ page: 'settings' })
    expect(document.activeElement).toBe(screen.getByRole('heading', { level: 1, name: 'Pengaturan' }))
    expect(screen.getAllByRole('heading', { level: 1 })).toHaveLength(1)
    update({ page: 'room' })
    expect(document.activeElement).toBe(screen.getByRole('heading', { level: 1, name: 'AURA' }))
  })
  test('the navigation marks the page', () => {
    show()
    // Two in the document, the CSS shows one: jsdom has no CSS.
    for (const navigation of screen.getAllByRole('navigation', { name: 'Halaman' })) {
      const links = within(navigation).getAllByRole('link')
      expect(links.map((link) => [link.textContent, link.getAttribute('href'), link.getAttribute('aria-current')])).toEqual([
        ['Kamar', '#kamar', null],
        ['Tanya', '#tanya', null],
        ['Radar', '#radar', null],
        ['Pengaturan', '#pengaturan', 'page'],
      ])
    }
  })
  test('status and banners are the same as on Kamar', () => {
    show({ steps: [online, config(), ['status', fx.offline]] })
    expect(screen.getByText('Offline')).toBeTruthy()
    expect(screen.getByText(/^Alat offline\./)).toBeTruthy()
  })
})
