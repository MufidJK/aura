import { cleanup, render, screen, within } from '@testing-library/react'
import userEvent from '@testing-library/user-event'
import { afterEach, describe, expect, test, vi } from 'vitest'
import * as fx from '../contract/fixtures.ts'
import type { DeviceMessage } from '../contract/messages.ts'
import { initialDeviceState, reduce, type DeviceState } from '../device/reduce.ts'
import type { RoomConnection } from '../session/session.ts'
import { RoomScreen } from './room.tsx'

afterEach(cleanup)

// A local time, so the test does not depend on the time zone of the computer.
const T0 = new Date(2026, 11, 22, 9, 12).getTime()
const TS = T0 / 1000
type Step = [DeviceMessage['kind'], object, boolean?]

const online: Step = ['status', { ...fx.online, ts: TS }, true]
const offline: Step = ['status', fx.offline]
const telemetry = (change: object = {}): Step => ['telemetry', { ...fx.telemetry, ts: TS, ...change }]
const acState = (ac: object = {}, change: object = {}): Step => [
  'state',
  { ...fx.state, ts: TS, ...change, ac: { ...fx.state.ac, ...ac } },
  true,
]

const play = (steps: Step[]) =>
  steps.reduce<DeviceState>(
    (state, [kind, body, retained = false]) => reduce(state, { kind, body } as DeviceMessage, T0, retained),
    initialDeviceState,
  )

function show(steps: Step[], { now = T0, connection = 'connected' as RoomConnection, connectedAt = T0 } = {}) {
  const onLogout = vi.fn()
  render(
    <RoomScreen
      deviceId="aura-01"
      connection={connection}
      connectedAt={connectedAt}
      device={play(steps)}
      now={now}
      onLogout={onLogout}
    />,
  )
  return { onLogout }
}
const region = (name: string) => within(screen.getByRole('region', { name }))
const line = () => document.querySelector('[data-slot="distance-line"]')
const page = () => document.body.textContent

test('waiting for the first telemetry: the text, and no zeros', () => {
  show([online])
  expect(screen.getByText('Menunggu data dari alat, paling lama 30 detik')).toBeTruthy()
  expect(region('Suhu kamar').queryByText(/\d.*°C/)).toBeNull()
  expect(page()).not.toMatch(/\b0\b/)
  expect(line()).toBeNull()
})

test('a device that sends nothing for 90 s: the promise of 30 s is taken back', () => {
  show([online], { now: T0 + 91_000 })
  expect(screen.queryByText(/paling lama 30 detik/)).toBeNull()
  expect(screen.getByText('Belum ada data dari alat. Cek apakah alat menyala.')).toBeTruthy()
})

test('live values', () => {
  show([online, telemetry(), acState()])
  expect(region('Suhu kamar').getByText('29,5')).toBeTruthy()
  expect(screen.getByText('78%')).toBeTruthy()
  expect(screen.getByText('120 lux')).toBeTruthy()
  expect(screen.getByText('Online')).toBeTruthy()
  expect(screen.queryByText(/Data terakhir/)).toBeNull()
})

test('no telemetry for 90 s: last known values with their time', () => {
  show([online, telemetry()], { now: T0 + 91_000 })
  expect(screen.getByText('29,5')).toBeTruthy()
  expect(screen.getByText('Data terakhir 09.12')).toBeTruthy()
})

describe('device offline', () => {
  test('banner with the time of the last data', () => {
    show([online, telemetry(), offline])
    expect(screen.getByText('Offline')).toBeTruthy()
    expect(screen.getByText(/^Alat offline\./).parentElement!.textContent).toContain('Data terakhir 09.12')
    expect(screen.getByText('29,5')).toBeTruthy()
  })
  test('without any data yet, it does not promise data', () => {
    show([offline])
    expect(screen.getByText(/Belum ada data sejak halaman dibuka/)).toBeTruthy()
    expect(screen.queryByText(/paling lama 30 detik/)).toBeNull()
  })
})

test('broker connection lost: banner, and the device is not called online', () => {
  show([online, telemetry()], { connection: 'reconnecting' })
  expect(screen.getByText('Koneksi terputus, mencoba lagi.')).toBeTruthy()
  expect(screen.queryByText('Online')).toBeNull()
  expect(screen.getByText('Data terakhir 09.12')).toBeTruthy()
})

test('broker not reachable after a refresh: says what to check', () => {
  show([], { connection: 'unreachable' })
  expect(screen.getByText(/Broker tidak bisa dihubungi/)).toBeTruthy()
  expect(screen.queryByText(/paling lama 30 detik/)).toBeNull()
})

test('one failed sensor changes only that value', () => {
  show([online, telemetry({ lux: null, lux_ok: false })])
  expect(screen.getAllByText('Sensor bermasalah')).toHaveLength(1)
  expect(screen.getByText('29,5')).toBeTruthy()
  expect(screen.queryByText(/lux/)).toBeNull()
})

test('the outlet probe is shown only when it has worked', () => {
  show([online, telemetry()])
  expect(screen.queryByText('Udara keluar AC')).toBeNull()
  cleanup()
  show([online, telemetry({ outlet_temp_c: 14.5, outlet_ok: true })])
  expect(screen.getByText('Udara keluar AC')).toBeTruthy()
  expect(screen.getByText('14,5 °C')).toBeTruthy()
})

describe('presence', () => {
  const radar = (r: object) => ({ radar: { target: 'none', moving_cm: null, still_cm: null, ok: true, ...r } })
  test('a still person: sentence and dot', () => {
    show([online, telemetry()])
    expect(region('Ada orang').getByText('Diam, 1,8 m dari alat')).toBeTruthy()
    expect(line()?.getAttribute('aria-hidden')).toBe('true')
    expect(line()?.querySelector<HTMLElement>('[data-slot="dot"]')?.style.left).toBe('30%')
  })
  test('a dot beyond 6 m stays at the end', () => {
    show([online, telemetry(radar({ target: 'moving', moving_cm: 750 }))])
    expect(screen.getByText('Bergerak, 7,5 m dari alat')).toBeTruthy()
    expect(line()?.querySelector<HTMLElement>('[data-slot="dot"]')?.style.left).toBe('100%')
  })
  test('no distance: no line', () => {
    show([online, telemetry(radar({ target: 'still' }))])
    expect(screen.getByText('Diam')).toBeTruthy()
    expect(line()).toBeNull()
  })
  test.each([
    ['unknown', 'Keberadaan orang belum diketahui'],
    ['leaving', 'Tidak ada orang terdeteksi, menunggu'],
    ['empty', 'Kamar kosong'],
  ])('%s: words without a line', (presence, words) => {
    show([online, telemetry({ presence })])
    expect(screen.getByRole('heading', { name: words })).toBeTruthy()
    expect(line()).toBeNull()
  })
  test('a failed radar is named', () => {
    show([online, telemetry({ presence: 'unknown', ...radar({ target: null, ok: false }) })])
    expect(region('Keberadaan orang belum diketahui').getByText('Sensor bermasalah')).toBeTruthy()
  })
})

describe('AC panel', () => {
  test('state, who, when, and that it is not measured', () => {
    show([online, acState({ power: 'off', source: 'remote' })])
    const panel = region('AC mati')
    expect(panel.getByText('Dimatikan lewat remote AC, sebelum 09.12')).toBeTruthy()
    expect(panel.getByText('Status dari perintah terakhir, belum dipastikan sensor.')).toBeTruthy()
  })
  test('a change that was seen has its exact time', () => {
    show([online, acState(), ['state', { ...fx.state, ts: TS + 60, ac: { ...fx.state.ac, power: 'off', source: 'button' } }]])
    expect(screen.getByText('Dimatikan lewat tombol di alat, 09.13')).toBeTruthy()
  })
  test('confirmed by the probe: no warning about it', () => {
    show([online, acState({ confirmed: true })])
    expect(region('AC menyala').queryByText(/belum dipastikan/)).toBeNull()
  })
  test('unknown, and nothing received yet', () => {
    show([online, acState({ power: 'unknown', source: null })])
    expect(screen.getByRole('heading', { name: 'Status AC belum diketahui' })).toBeTruthy()
    cleanup()
    show([online])
    expect(screen.getByRole('heading', { name: 'Menunggu status AC' })).toBeTruthy()
  })
  test('compressor countdown as text, gone at zero', () => {
    const steps = [online, acState({ power: 'off' }, { compressor_wait_s: 134 })]
    show(steps)
    expect(screen.getByText('Bisa dinyalakan 2:14 lagi')).toBeTruthy()
    expect(screen.getByText('Jeda 3 menit untuk melindungi kompresor AC.')).toBeTruthy()
    cleanup()
    show(steps, { now: T0 + 134_000 })
    expect(screen.queryByText(/Bisa dinyalakan/)).toBeNull()
  })
  test('an old AC state is marked when the device is gone', () => {
    show([online, acState(), offline])
    expect(region('AC menyala').getByText('Status terakhir yang diketahui.')).toBeTruthy()
  })
  test('an unknown state is not called the last known one', () => {
    show([acState({ power: 'unknown', source: null }), offline])
    expect(screen.getByRole('heading', { name: 'Status AC belum diketahui' })).toBeTruthy()
    expect(screen.queryByText('Status terakhir yang diketahui.')).toBeNull()
  })
  test('has no button in this version', () => {
    show([online, telemetry(), acState()])
    expect(screen.getAllByRole('button').map((button) => button.textContent)).toEqual(['Keluar'])
  })
})

describe('events', () => {
  test('empty', () => {
    show([online])
    expect(region('Kejadian terakhir').getByText('Belum ada kejadian sejak halaman dibuka.')).toBeTruthy()
  })
  test('newest first, with time', () => {
    show([
      online,
      ['event', { v: 1, ts: TS, type: 'boot', detail: {} }],
      ['event', { v: 1, ts: TS + 60, type: 'remote_seen', detail: { power: 'off' } }],
    ])
    const items = region('Kejadian terakhir').getAllByRole('listitem')
    expect(items.map((item) => item.textContent)).toEqual([
      '09.13AC dimatikan lewat remote AC',
      '09.12Alat menyala',
    ])
  })
})

test('one h1, one polite live region with the status only, and log out', async () => {
  const { onLogout } = show([online, telemetry(), acState()])
  expect(screen.getAllByRole('heading', { level: 1 })).toHaveLength(1)
  expect(screen.getAllByRole('status').map((node) => node.textContent)).toEqual(['Alat online'])
  await userEvent.click(screen.getByRole('button', { name: 'Keluar' }))
  expect(onLogout).toHaveBeenCalledOnce()
})
