import { cleanup, render, screen, within } from '@testing-library/react'
import userEvent from '@testing-library/user-event'
import { afterEach, describe, expect, test, vi } from 'vitest'
import * as fx from '../contract/fixtures.ts'
import type { DeviceMessage } from '../contract/messages.ts'
import { initialDeviceState, reduce, type DeviceState } from '../device/reduce.ts'
import type { AcCommand } from '../device/control.ts'
import type { RoomConnection } from '../session/session.ts'
import { testChat } from '../ask/test-chat.ts'
import { SignedInScreen } from './signed-in.tsx'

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

interface Look {
  now?: number
  connection?: RoomConnection
  connectedAt?: number
  command?: AcCommand | null
}

function show(steps: Step[], { now = T0, connection = 'connected', connectedAt = T0, command = null }: Look = {}) {
  const onAc = vi.fn()
  const view = (next: { steps: Step[]; command: AcCommand | null; now: number }) => (
    <SignedInScreen
      page="room"
      deviceId="aura-01"
      connection={connection}
      connectedAt={connectedAt}
      device={play(next.steps)}
      email="member@example.com"
      command={next.command}
      settings={null}
      radar={{ limits: null, past: () => [], start: () => () => {} }}
      radarRefused={false}
      chat={testChat()}
      updateRequest={null}
      onUpdate={() => {}}
      theme="system"
      language="id"
      now={next.now}
      onAc={onAc}
      onSetting={() => {}}
      onTheme={() => {}}
      onLanguage={() => {}}
      onLogout={() => {}}
    />
  )
  const { rerender } = render(view({ steps, command, now }))
  return {
    onAc,
    update: (next: { steps?: Step[]; command?: AcCommand | null; now?: number }) =>
      rerender(view({ steps, command, now, ...next })),
  }
}
const buttons = () => screen.queryAllByRole('button').map((button) => button.textContent)
const button = (name: string | RegExp) => screen.getByRole('button', { name })
const isLocked = (name: string | RegExp) => button(name).getAttribute('aria-disabled') === 'true'
const liveRegion = () => screen.getByRole('status').textContent
const region = (name: string) => within(screen.getByRole('region', { name }))
const line = () => document.querySelector('[data-slot="distance-line"]')
const page = () => document.body.textContent

test('waiting for the first telemetry: the text, and no zeros', () => {
  show([online])
  expect(screen.getByText('Menunggu data dari alat, paling lama 15 detik')).toBeTruthy()
  expect(region('Suhu kamar').queryByText(/\d.*°C/)).toBeNull()
  expect(page()).not.toMatch(/\b0\b/)
  expect(line()).toBeNull()
})

test('a device that sends nothing for 90 s: the promise of 15 s is taken back', () => {
  show([online], { now: T0 + 91_000 })
  expect(screen.queryByText(/paling lama 15 detik/)).toBeNull()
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
    expect(screen.queryByText(/paling lama 15 detik/)).toBeNull()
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
  expect(screen.queryByText(/paling lama 15 detik/)).toBeNull()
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

describe('cooling forecast', () => {
  const minutesOn = (minutes: number, sessions = 3): Step[] => [
    online,
    telemetry(),
    acState(),
    ['cooling', { ...fx.cooling, on_ts: TS - minutes * 60, sessions: Array(sessions).fill(fx.cooling.sessions[0]) }, true],
  ]
  const readings = () => region('Suhu kamar')
  test('the temperature in 30 minutes, called an estimate, with its range', () => {
    show(minutesOn(20))
    expect(readings().getByText('Perkiraan 30 menit lagi')).toBeTruthy()
    expect(readings().getByText('Sekitar 27,7 °C')).toBeTruthy()
    expect(readings().getByText('Kisaran 27,1 sampai 28,3 °C')).toBeTruthy()
  })
  test('a new room: how many sessions it has seen, and no number', () => {
    show(minutesOn(20, 1))
    expect(readings().getByText('AURA masih belajar kamar ini, baru 1 dari 3 sesi AC.')).toBeTruthy()
    expect(page()).not.toMatch(/Sekitar|Kisaran/)
  })
  test('the first 10 minutes: when it comes, and no number', () => {
    show(minutesOn(4))
    expect(readings().getByText('Muncul 10 menit setelah AC menyala.')).toBeTruthy()
    expect(page()).not.toMatch(/Sekitar|Kisaran/)
  })
  test('older firmware, an AC that is off, or no connection: not mentioned', () => {
    show([online, telemetry(), acState()])
    expect(page()).not.toContain('Perkiraan')
    cleanup()
    show([...minutesOn(20), acState({ power: 'off' })])
    expect(page()).not.toContain('Perkiraan')
    cleanup()
    show(minutesOn(20), { connection: 'reconnecting' })
    expect(page()).not.toContain('Perkiraan')
  })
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
  test('a failed radar is named, and the room is not called empty', () => {
    show([online, telemetry({ presence: 'empty', ...radar({ target: null, ok: false }) })])
    expect(region('Keberadaan orang belum diketahui').getByText('Sensor bermasalah')).toBeTruthy()
    expect(screen.queryByText('Kamar kosong')).toBeNull()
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
  test('compressor countdown with its reason, gone at zero', () => {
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
})

describe('AC button', () => {
  const known = (power: string, wait = 0) => [online, acState({ power }, { compressor_wait_s: wait })]
  const sending = (power: 'on' | 'off'): AcCommand => ({ phase: 'sending', id: 'c-1', power })
  const refused = (power: 'on' | 'off', reason: string | null, retryAfterS = 0): AcCommand => ({
    phase: 'refused',
    id: 'c-1',
    power,
    reason,
    retryAfterS,
    at: T0,
  })

  test.each([
    ['on', ['Matikan AC']],
    ['off', ['Nyalakan AC']],
    ['unknown', ['Nyalakan AC', 'Matikan AC']],
  ])('AC %s: %j', (power, names) => {
    show(known(power))
    expect(buttons()).toEqual(names)
    for (const name of names) expect(isLocked(name)).toBe(false)
  })
  test('no button before the first state', () => {
    show([online])
    expect(buttons()).toEqual([])
  })
  test('a press asks for exactly that', async () => {
    const { onAc } = show(known('unknown'))
    await userEvent.click(button('Matikan AC'))
    expect(onAc.mock.calls).toEqual([['off']])
  })
  test('compressor wait: the time is only in the button, and pressing it does nothing', async () => {
    const { onAc } = show(known('off', 134))
    expect(isLocked('Bisa dinyalakan 2:14 lagi')).toBe(true)
    expect(page()!.match(/2:14/g)).toHaveLength(1)
    await userEvent.click(button(/^Bisa dinyalakan/))
    await userEvent.tab()
    await userEvent.keyboard('{Enter} ')
    expect(onAc).not.toHaveBeenCalled()
  })
  test('a locked button can still be reached with the keyboard', async () => {
    show(known('off', 134))
    for (let i = 0; i < 10 && document.activeElement !== button(/^Bisa/); i++) await userEvent.tab()
    expect(document.activeElement).toBe(button(/^Bisa/))
  })
  test('"off" stays usable during the wait', () => {
    show(known('unknown', 134))
    expect(isLocked(/^Bisa dinyalakan/)).toBe(true)
    expect(isLocked('Matikan AC')).toBe(false)
    cleanup()
    show(known('on', 134))
    expect(buttons()).toEqual(['Matikan AC'])
    expect(isLocked('Matikan AC')).toBe(false)
  })
  test('while it is sent: "Mengirim" in the pressed button, the other one locked', async () => {
    const { onAc } = show(known('unknown'), { command: sending('on') })
    expect(buttons()).toEqual(['Mengirim', 'Matikan AC'])
    for (const each of screen.getAllByRole('button')) await userEvent.click(each)
    expect(onAc).not.toHaveBeenCalled()
  })
  test('the pressed button stays when the state changes before the answer', () => {
    show(known('off'), { command: sending('off') })
    expect(buttons()).toEqual(['Mengirim'])
  })
  test('offline or no connection: locked', () => {
    show([...known('on'), offline])
    expect(isLocked('Matikan AC')).toBe(true)
    cleanup()
    show(known('on'), { connection: 'reconnecting' })
    expect(isLocked('Matikan AC')).toBe(true)
  })
  test('the focus stays on the button when the pressed one is gone', async () => {
    const { update } = show(known('unknown'))
    await userEvent.click(button('Matikan AC'))
    update({ command: sending('off') })
    update({ steps: known('off', 180), command: { phase: 'accepted', id: 'c-1', power: 'off', at: T0 } })
    expect(document.activeElement).toBe(button('Bisa dinyalakan 3:00 lagi'))
  })

  describe('answer', () => {
    const line = 'Perintah sudah dikirim ke AC.'
    test('accepted: for 30 s, and in the live region', () => {
      const command: AcCommand = { phase: 'accepted', id: 'c-1', power: 'on', at: T0 }
      const { update } = show(known('on'), { command })
      expect(region('AC menyala').getByText(line)).toBeTruthy()
      expect(liveRegion()).toContain(line)
      update({ now: T0 + 30_000 })
      expect(page()).not.toContain(line)
    })
    test('refused with a time that counts down, and is not read aloud every second', () => {
      const command = refused('off', 'too_fast', 12)
      const { update } = show(known('on'), { command })
      expect(region('AC menyala').getByText(/Coba lagi dalam 0:12\.$/)).toBeTruthy()
      expect(isLocked('Matikan AC')).toBe(true)
      const spoken = liveRegion()
      update({ now: T0 + 1000 })
      expect(region('AC menyala').getByText(/Coba lagi dalam 0:11\.$/)).toBeTruthy()
      expect(liveRegion()).toBe(spoken)
      update({ now: T0 + 12_000 })
      expect(page()).not.toContain('Coba lagi')
      expect(isLocked('Matikan AC')).toBe(false)
    })
    test('refused for the compressor: the time is in the button', () => {
      show(known('off'), { command: refused('on', 'compressor_wait', 95) })
      expect(isLocked('Bisa dinyalakan 1:35 lagi')).toBe(true)
      expect(page()!.match(/1:35/g)).toHaveLength(1)
      expect(region('AC mati').getByText(/^AC belum dinyalakan: jeda 3 menit/)).toBeTruthy()
    })
    test.each([
      ['no_code', /^AC belum dinyalakan: kode remote AC belum direkam di alat\. Rekam kode remote di alat dulu\.$/],
      ['moon', /^AC belum dinyalakan: alasannya belum dikenal\.$/],
      [null, /^AC belum dinyalakan: alasannya belum dikenal\.$/],
    ])('refused: %s', (reason, words) => {
      show(known('off'), { command: refused('on', reason) })
      expect(region('AC mati').getByText(words)).toBeTruthy()
    })
    test('not sent, and unknown, are not the same', () => {
      show(known('off'), { command: { phase: 'not_sent', power: 'on' } })
      expect(region('AC mati').getByText('Perintah tidak dikirim karena koneksi terputus.')).toBeTruthy()
      cleanup()
      show(known('off'), { command: { phase: 'unknown', id: 'c-1', power: 'on' } })
      expect(region('AC mati').getByText(/^Alat belum menjawab\. Perintah mungkin tetap sampai/)).toBeTruthy()
      expect(page()).not.toContain('tidak dikirim')
    })
    test('is gone while the next command is sent', () => {
      const { update } = show(known('off'), { command: refused('on', 'no_code') })
      update({ command: sending('on') })
      expect(page()).not.toContain('AC belum')
    })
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

test('one h1, and one polite live region with the status', () => {
  show([online, telemetry(), acState()])
  expect(screen.getAllByRole('heading', { level: 1 })).toHaveLength(1)
  expect(screen.getAllByRole('status').map((node) => node.textContent)).toEqual(['Alat online'])
})

test.each(['offline', 'reconnecting'])('%s: nobody knows whether somebody is there, the readings stay', (how) => {
  if (how === 'offline') show([online, telemetry(), offline])
  else show([online, telemetry()], { connection: 'reconnecting' })
  expect(screen.getByRole('heading', { name: 'Keberadaan orang belum diketahui' })).toBeTruthy()
  expect(line()).toBeNull()
  expect(screen.getByText('29,5')).toBeTruthy()
})
