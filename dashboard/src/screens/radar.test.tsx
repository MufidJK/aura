import { act, cleanup, fireEvent, render, screen, within } from '@testing-library/react'
import { StrictMode, type ComponentProps } from 'react'
import { afterEach, beforeEach, describe, expect, test, vi } from 'vitest'
import type { RadarSetup } from '../contract/messages.ts'
import * as fx from '../contract/fixtures.ts'
import { initialDeviceState } from '../device/reduce.ts'
import type { RadarFrame, RadarSource } from '../radar/types.ts'
import type { Page } from '../navigation.ts'
import { RadarScreen } from './radar.tsx'
import { testChat } from '../ask/test-chat.ts'
import { SignedInScreen } from './signed-in.tsx'

const T0 = new Date(2026, 11, 23, 14, 18, 0).getTime()
const setup = fx.radarSetup as RadarSetup

beforeEach(() => {
  vi.useFakeTimers()
  vi.setSystemTime(T0)
})
afterEach(() => {
  cleanup()
  vi.useRealTimers()
})

const nobody = (second: number): RadarFrame => ({
  at: T0 + second * 1000,
  ok: true,
  distanceCm: null,
  moving: false,
  still: false,
  moveEnergy: [5, 5, 5, 5, 5, 5, 5, 5, 5],
  stillEnergy: [0, 0, 5, 5, 5, 5, 5, 5, 5],
  lux: 122,
})
const walking = (second: number, distanceCm = 441): RadarFrame => ({
  ...nobody(second),
  distanceCm,
  moving: true,
  still: true,
  moveEnergy: [5, 5, 5, 5, 5, 38, 87, 5, 5],
  stillEnergy: [0, 0, 5, 5, 5, 5, 48, 5, 5],
})

const broken = (second: number): RadarFrame => ({ ...nobody(second), ok: false, moveEnergy: null, stillEnergy: null })
const withoutEnergies = (second: number): RadarFrame => ({ ...walking(second), moveEnergy: null, stillEnergy: null })

/** The page while the device is online and all is well. */
type Situation = Partial<ComponentProps<typeof RadarScreen>> & { source: RadarSource }
const radarPage = (props: Situation) => (
  <RadarScreen connected online onlineSince={T0} setup={setup} refused={false} {...props} />
)

/** A source that gives a frame only when the test says so. */
function handSource(past: RadarFrame[] = []) {
  const listeners = new Set<(frame: RadarFrame) => void>()
  const readLimits = vi.fn()
  const source: RadarSource = {
    get limits() {
      readLimits()
      return limits
    },
    past: () => past,
    start(onFrame) {
      listeners.add(onFrame)
      return () => listeners.delete(onFrame)
    },
  }
  return {
    source,
    listeners,
    readLimits,
    give: (...frames: RadarFrame[]) => act(() => frames.forEach((frame) => listeners.forEach((listener) => listener(frame)))),
  }
}
const limits = { move: [50, 50, 40, 30, 20, 15, 15, 15, 15], still: [0, 0, 40, 40, 30, 30, 20, 20, 20] }

const region = (name: string) => screen.getByRole('region', { name })
const readout = (name: string) => region(name).querySelector('[data-slot="readout"]')?.textContent
const counters = () => [...region('Sejak halaman dibuka').querySelectorAll('dd')].map((value) => value.textContent)
const log = () => within(region('Catatan radar')).queryAllByRole('listitem').map((line) => line.textContent)
const press = (name: string) => fireEvent.click(screen.getByRole('button', { name }))
const page = () => document.body.textContent

test('the sections are in the order of the design, after the box', () => {
  render(radarPage({ source: handSource().source }))
  expect(screen.getAllByRole('heading').map((heading) => heading.textContent)).toEqual([
    'Radar',
    'Jarak dari alat',
    'Sejak halaman dibuka',
    'Gerakan per zona',
    'Orang diam per zona',
    'Jarak (meter)',
    'Cahaya (lux)',
    'Catatan radar',
    'Setelan radar',
  ])
  const text = page()!
  expect(text.indexOf('Menunggu data radar')).toBeGreaterThan(-1)
  expect(text.indexOf('Menunggu data radar')).toBeLessThan(text.indexOf('Jarak dari alat'))
  expect(document.activeElement).toBe(screen.getByRole('heading', { level: 1, name: 'Radar' }))
})

test('somebody is there: distance, kinds, counters, charts, log', () => {
  const { source, give } = handSource([nobody(0)])
  render(radarPage({ source: source }))
  expect(counters()).toEqual(['0:00', '0:00', '0:00'])
  give(walking(1), walking(2))
  expect(region('Jarak dari alat').textContent).toContain('4,41m')
  expect(region('Jarak dari alat').textContent).toContain('Bergerakya')
  expect(region('Jarak dari alat').textContent).toContain('Diamya')
  expect(region('Jarak dari alat').querySelector('[data-slot="dot"]')).not.toBeNull()
  expect(counters()).toEqual(['0:00', '0:02', '0:00'])
  expect(readout('Gerakan per zona')).toBe('Terkuat di zona 6: energi 87, batas 15')
  expect(readout('Orang diam per zona')).toBe('Terkuat di zona 6: energi 48, batas 20')
  expect(readout('Jarak (meter)')).toBe('Sekarang: 4,41 m')
  expect(readout('Cahaya (lux)')).toBe('Sekarang: 122 lux, tertinggi: 122 lux')
  expect(log()).toEqual([
    '14.18.014,41 mGerak 5: 38 (15), 6: 87 (15). Diam 6: 48 (20)',
    '14.18.00Tidak ada yang terdeteksi',
  ])
})

test('the dot of a kind is filled only when it is detected', () => {
  render(radarPage({ source: handSource([{ ...walking(0), still: false }]).source }))
  const filled = [...region('Jarak dari alat').querySelectorAll('dl > div')].map((row) => [
    row.querySelector('dt')?.textContent,
    row.querySelector('[aria-hidden]')?.classList.contains('bg-primary'),
  ])
  expect(filled).toEqual([['Bergerak', true], ['Diam', false]])
})

test('a source can be a class', () => {
  class Source implements RadarSource {
    limits = limits
    first = walking(0)
    past() {
      return [this.first]
    }
    start() {
      return () => {}
    }
  }
  render(radarPage({ source: new Source() }))
  expect(readout('Jarak (meter)')).toBe('Sekarang: 4,41 m')
})

test('nothing detected is in words, never a zero, and the line has no dot', () => {
  render(radarPage({ source: handSource([nobody(0)]).source }))
  const distance = region('Jarak dari alat')
  expect(distance.textContent).toContain('Tidak terdeteksi')
  expect(distance.textContent).not.toMatch(/0,00/)
  expect(distance.textContent).toContain('Bergeraktidak')
  expect(distance.textContent).toContain('Diamtidak')
  expect(distance.querySelector('[data-slot="distance-line"]')).not.toBeNull()
  expect(distance.querySelector('[data-slot="dot"]')).toBeNull()
})

test('a source without a first frame: no zeros and no claim that the room is empty', () => {
  render(radarPage({ source: handSource().source }))
  expect(region('Jarak dari alat').textContent).toContain('Belum ada data')
  expect(region('Jarak dari alat').textContent).not.toContain('Tidak terdeteksi')
  expect(region('Jarak dari alat').textContent).not.toContain('tidak')
  expect(readout('Gerakan per zona')).toBe('Belum ada data')
  expect(log()).toEqual([])
})

describe('pause', () => {
  test('freezes all that is shown, and going on counts the paused time', () => {
    const { source, give } = handSource([walking(0)])
    render(radarPage({ source: source }))
    give(walking(1))
    expect(page()).toContain('Diperbarui tiap detik')
    vi.setSystemTime(T0 + 1400)
    press('Jeda')
    expect(page()).toContain('Dijeda pukul 14.18.01')
    const frozen = document.querySelector('.grid')!.innerHTML

    give(walking(2, 300), nobody(3), nobody(4))
    expect(document.querySelector('.grid')!.innerHTML).toBe(frozen)

    press('Lanjutkan')
    expect(page()).toContain('Diperbarui tiap detik')
    expect(region('Jarak dari alat').textContent).toContain('Tidak terdeteksi')
    expect(counters()).toEqual(['0:00', '0:02', '0:02'])
    expect(log()[0]).toContain('14.18.03')
  })
  test('a value in a paused chart can still be chosen', () => {
    render(radarPage({ source: handSource([walking(0)]).source }))
    press('Jeda')
    fireEvent.pointerMove(within(region('Gerakan per zona')).getByRole('img'), { pointerType: 'mouse', clientX: 0 })
    expect(readout('Gerakan per zona')).toBe('Zona 0: energi 5, batas 50')
  })
  test('keeps the limits and the settings of its moment', () => {
    const { source } = handSource([walking(0)])
    const { rerender } = render(radarPage({ source }))
    press('Jeda')
    const frozen = document.querySelector('.grid')!.innerHTML
    const nineties = limits.move.map(() => 99)
    const changed: RadarSource = { past: source.past, start: source.start, limits: { move: nineties, still: nineties } }
    rerender(radarPage({ source: changed, setup: { ...setup, unoccupied_s: 30 } as RadarSetup }))
    expect(document.querySelector('.grid')!.innerHTML).toBe(frozen)
    press('Lanjutkan')
    expect(region('Setelan radar').textContent).toContain('30 detik')
    expect(region('Gerakan per zona').textContent).toContain('batas 99')
  })
  test('ends with the visit, and a new visit counts from 0', () => {
    const { source, give } = handSource([walking(0)])
    const { unmount } = render(radarPage({ source: source }))
    give(walking(1))
    press('Jeda')
    unmount()
    render(radarPage({ source: source }))
    expect(screen.getByRole('button', { name: 'Jeda' })).toBeTruthy()
    expect(counters()).toEqual(['0:00', '0:00', '0:00'])
  })
})

test('one listener in strict mode, each second counts once, and none is left', () => {
  const { source, listeners, give } = handSource([walking(0)])
  const { unmount } = render(
    <StrictMode>
      {radarPage({ source })}
    </StrictMode>,
  )
  expect(listeners.size).toBe(1)
  give(walking(1), walking(2))
  expect(counters()).toEqual(['0:00', '0:02', '0:00'])
  unmount()
  expect(listeners.size).toBe(0)
})

test('the clock of the page above does not draw the radar again', () => {
  const { source, readLimits } = handSource([walking(0)])
  const view = (now: number) => (
    <div data-now={now}>
      {radarPage({ source })}
    </div>
  )
  const { rerender } = render(view(1))
  readLimits.mockClear()
  rerender(view(2))
  expect(readLimits).not.toHaveBeenCalled()
})

const BOXES = {
  old: 'Alat perlu diperbaruiFirmware di alat belum bisa mengirim data radar. Perbarui firmware lewat kabel USB.',
  waiting: 'Menunggu data radarData muncul dalam beberapa detik kalau alat online.',
  error: 'Radar bermasalahAlat tidak menerima data dari radar. Cek kabel dan daya 5V radar.',
  energies:
    'Energi per zona belum adaJarak dan cahaya tetap asli. Cabut listrik alat, tunggu 5 detik, lalu colok lagi.',
}
const box = () => document.querySelector('[data-slot="radar-state"]')?.textContent ?? null
const line = () => screen.getByRole('heading', { level: 1 }).nextElementSibling?.textContent
const wait = (ms: number) => act(() => vi.advanceTimersByTime(ms))
/** Nothing on the page may look like the present. */
const expectNoOldNumbers = () => {
  const distance = region('Jarak dari alat')
  expect(distance.textContent).toContain('Belum ada data')
  expect(distance.textContent).not.toMatch(/\d,\d|ya|Tidak terdeteksi/)
  expect(distance.querySelector('[data-slot="dot"]')).toBeNull()
  expect(readout('Gerakan per zona')).toBe('Belum ada data')
  expect(readout('Orang diam per zona')).toBe('Belum ada data')
  expect(page()).not.toContain('Diperbarui tiap detik')
  expect(page()).not.toContain('Sekarang:')
}

describe('the state of the data', () => {
  test('live: no box', () => {
    render(radarPage({ source: handSource([walking(0)]).source }))
    expect(box()).toBeNull()
    expect(line()).toBe('Diperbarui tiap detik')
  })
  test.each([
    ['no connection', { connected: false }],
    ['the device is offline', { online: false, onlineSince: null }],
  ])('%s: no box, because the banner says it, and no old number looks live', (_name, situation) => {
    render(radarPage({ source: handSource([walking(0)]).source, ...situation }))
    expect(box()).toBeNull()
    expect(line()).toBe('Data terakhir 14.18.00')
    expectNoOldNumbers()
    // The 2 minutes stay, with the time of the last value.
    expect(readout('Jarak (meter)')).toBe('14.18.00: 4,41 m')
  })
  test('old firmware: only after 5 s online without radar/setup', () => {
    render(radarPage({ source: handSource().source, setup: null }))
    wait(4900)
    expect(box()).toBe(BOXES.waiting)
    wait(400)
    expect(box()).toBe(BOXES.old)
  })
  test('online for longer than 5 s when the page is opened: old firmware at once', () => {
    render(radarPage({ source: handSource().source, setup: null, onlineSince: T0 - 60_000 }))
    expect(box()).toBe(BOXES.old)
  })
  test('refused: old firmware at once', () => {
    render(radarPage({ source: handSource().source, refused: true }))
    expect(box()).toBe(BOXES.old)
  })
  test('waiting for the first frame', () => {
    const { source, give } = handSource()
    render(radarPage({ source }))
    expect(box()).toBe(BOXES.waiting)
    expect(line()).toBe('Belum ada data')
    give(walking(0))
    expect(box()).toBeNull()
  })
  test('after 5 s without a frame the old numbers disappear, and they come back with the next one', () => {
    const { source, give } = handSource([walking(0)])
    render(radarPage({ source }))
    wait(4900)
    expect(region('Jarak dari alat').textContent).toContain('4,41')
    expect(line()).toBe('Diperbarui tiap detik')
    wait(400)
    expect(box()).toBe(BOXES.waiting)
    expect(line()).toBe('Data terakhir 14.18.00')
    expectNoOldNumbers()
    expect(region('Jarak (meter)').querySelector('[data-slot="line"]')).not.toBeNull()
    give(walking(6))
    expect(box()).toBeNull()
    expect(line()).toBe('Diperbarui tiap detik')
    expect(region('Jarak dari alat').textContent).toContain('4,41')
  })
  test('after a sleep of the laptop, old numbers are gone at once, also when the clock was set back', () => {
    for (const moved of [3_600_000, -3_600_000]) {
      render(radarPage({ source: handSource([walking(0)]).source }))
      vi.setSystemTime(T0 + moved)
      wait(300)
      expectNoOldNumbers()
      cleanup()
      vi.setSystemTime(T0)
    }
  })
  test('radar error: not "nothing detected", not counted, and not in the log', () => {
    const { source, give } = handSource([walking(0)])
    render(radarPage({ source }))
    give(walking(1), broken(2), broken(3))
    expect(box()).toBe(BOXES.error)
    expect(line()).toBe('Diperbarui tiap detik')
    expect(region('Jarak dari alat').textContent).toContain('Belum ada data')
    expect(region('Jarak dari alat').textContent).not.toContain('Tidak terdeteksi')
    expect(readout('Jarak (meter)')).toBe('Sekarang: belum ada data')
    expect(counters()).toEqual(['0:00', '0:01', '0:00'])
    expect(log()).toHaveLength(1)
  })
  test('no energies: the distance stays, and no zeros', () => {
    render(radarPage({ source: handSource([withoutEnergies(0)]).source }))
    expect(box()).toBe(BOXES.energies)
    expect(region('Jarak dari alat').textContent).toContain('4,41')
    expect(readout('Gerakan per zona')).toBe('Belum ada data')
    expect(log()).toEqual(['14.18.004,41 mBergerak'])
  })
  test('a pause keeps the box and the numbers of its moment', () => {
    render(radarPage({ source: handSource([walking(0)]).source }))
    press('Jeda')
    wait(20_000)
    expect(line()).toBe('Dijeda pukul 14.18.00')
    expect(region('Jarak dari alat').textContent).toContain('4,41')
    expect(box()).toBeNull()
    press('Lanjutkan')
    expect(box()).toBe(BOXES.waiting)
    expectNoOldNumbers()
  })
})

describe('the settings of the radar', () => {
  const facts = () => [...region('Setelan radar').querySelectorAll('dd')].map((value) => value.textContent)
  const show = (change: Partial<RadarSetup> | null) =>
    render(radarPage({ source: handSource().source, setup: change && ({ ...setup, ...change } as RadarSetup) }))

  test('as the radar said', () => {
    show({})
    expect(facts()).toEqual(['8 (6 m)', '5 detik', '0,75 m'])
  })
  test('two farthest zones, and another time', () => {
    show({ max_still_zone: 6, unoccupied_s: 30 })
    expect(facts()).toEqual(['8 (6 m) dan 6 (4,5 m)', '30 detik', '0,75 m'])
  })
  test.each([['the radar did not answer', fx.radarSetupUnknown as RadarSetup], ['no message', null]])('%s', (_name, unknown) => {
    show(unknown)
    expect(facts()).toEqual(['Belum ada data', 'Belum ada data', '0,75 m'])
  })
})

describe('in the app', () => {
  const view = (shown: Page, source: RadarSource) => (
    <SignedInScreen
      page={shown}
      deviceId="aura-01"
      email="member@example.com"
      connection="connected"
      connectedAt={T0}
      device={{ ...initialDeviceState, status: fx.online as never, onlineSince: T0, radarSetup: setup }}
      command={null}
      settings={null}
      radar={source}
      radarRefused={false}
      chat={testChat()}
      updateRequest={null}
      onUpdate={() => {}}
      theme="system"
      language="id"
      now={T0}
      onAc={() => {}}
      onSetting={() => {}}
      onTheme={() => {}}
      onLanguage={() => {}}
      onLogout={() => {}}
    />
  )

  test('no radar value and no box is in the live region', () => {
    const { source, give } = handSource([walking(0)])
    render(view('radar', source))
    const live = screen.getByRole('status').textContent
    give(walking(1), broken(2))
    expect(page()).toContain('Radar bermasalah')
    expect(screen.getByRole('status').textContent).toBe(live)
    expect(document.querySelectorAll('[aria-live], [role="status"], [role="alert"], [role="log"]')).toHaveLength(1)
  })
  test('only the Radar page is "open", and leaving it leaves no timer', () => {
    // jsdom has short tasks of its own after a change of the focus. They end within 100 ms.
    const timers = () => {
      wait(100)
      return vi.getTimerCount()
    }
    const { source, listeners } = handSource([walking(0)])
    const { rerender } = render(view('settings', source))
    expect(listeners.size).toBe(0)
    rerender(view('radar', source))
    expect(listeners.size).toBe(1)
    rerender(view('room', source))
    expect(listeners.size).toBe(0)
    expect(timers()).toBe(0)
  })
})

test('no radar file can reach the device: they import no connection, session, or MQTT', () => {
  const files = import.meta.glob<string>(
    ['../radar/*.ts', '../components/radar/*.{ts,tsx}', './radar.tsx', '../use-radar.ts', '!../**/*.test.*'],
    { query: '?raw', import: 'default', eager: true },
  )
  expect(Object.keys(files).length).toBeGreaterThanOrEqual(12)
  for (const [name, code] of Object.entries(files)) {
    expect(code, name).not.toMatch(/from '[^']*(\/connection\/|\/session\/|mqtt)/)
  }
})
