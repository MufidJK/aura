import { act, cleanup, fireEvent, render, screen, within } from '@testing-library/react'
import { StrictMode } from 'react'
import { afterEach, beforeEach, describe, expect, test, vi } from 'vitest'
import { initialDeviceState } from '../device/reduce.ts'
import type { RadarFrame, RadarSource } from '../radar/types.ts'
import type { Page } from '../navigation.ts'
import { RadarScreen } from './radar.tsx'
import { SignedInScreen } from './signed-in.tsx'

const T0 = new Date(2026, 11, 23, 14, 18, 0).getTime()
const NOTICE = 'Halaman ini belum membaca radar di alat. Semua angka di bawah dibuat aplikasi.'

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

test('the sections are in the order of the design, after the notice', () => {
  render(<RadarScreen source={handSource().source} />)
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
  expect(text.indexOf('Data contoh')).toBeGreaterThan(-1)
  expect(text.indexOf(NOTICE)).toBeGreaterThan(text.indexOf('Data contoh'))
  expect(text.indexOf(NOTICE)).toBeLessThan(text.indexOf('Jarak dari alat'))
  expect(document.activeElement).toBe(screen.getByRole('heading', { level: 1, name: 'Radar' }))
})

test('somebody is there: distance, kinds, counters, charts, log', () => {
  const { source, give } = handSource([nobody(0)])
  render(<RadarScreen source={source} />)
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
  expect(readout('Cahaya (lux)')).toBe('Sekarang: 122 lux')
  expect(log()).toEqual([
    '14.18.014,41 mGerak 5: 38 (15), 6: 87 (15). Diam 6: 48 (20)',
    '14.18.00Tidak ada yang terdeteksi',
  ])
})

test('the dot of a kind is filled only when it is detected', () => {
  render(<RadarScreen source={handSource([{ ...walking(0), still: false }]).source} />)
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
  render(<RadarScreen source={new Source()} />)
  expect(readout('Jarak (meter)')).toBe('Sekarang: 4,41 m')
})

test('nothing detected is in words, never a zero, and the line has no dot', () => {
  render(<RadarScreen source={handSource([nobody(0)]).source} />)
  const distance = region('Jarak dari alat')
  expect(distance.textContent).toContain('Tidak terdeteksi')
  expect(distance.textContent).not.toMatch(/0,00/)
  expect(distance.textContent).toContain('Bergeraktidak')
  expect(distance.textContent).toContain('Diamtidak')
  expect(distance.querySelector('[data-slot="distance-line"]')).not.toBeNull()
  expect(distance.querySelector('[data-slot="dot"]')).toBeNull()
})

test('a source without a first frame: no zeros and no claim that the room is empty', () => {
  render(<RadarScreen source={handSource().source} />)
  expect(region('Jarak dari alat').textContent).toContain('Belum ada data')
  expect(region('Jarak dari alat').textContent).not.toContain('Tidak terdeteksi')
  expect(region('Jarak dari alat').textContent).not.toContain('tidak')
  expect(readout('Gerakan per zona')).toBe('Belum ada data')
  expect(log()).toEqual([])
})

describe('pause', () => {
  test('freezes all that is shown, and going on counts the paused time', () => {
    const { source, give } = handSource([walking(0)])
    render(<RadarScreen source={source} />)
    give(walking(1))
    expect(page()).toContain('Diperbarui tiap detik')
    vi.setSystemTime(T0 + 1400)
    press('Jeda')
    expect(page()).toContain('Dijeda pukul 14.18.01')
    const frozen = document.querySelector('.grid')!.innerHTML

    give(walking(2, 300), nobody(3), nobody(4))
    expect(document.querySelector('.grid')!.innerHTML).toBe(frozen)
    expect(page()).toContain(NOTICE)

    press('Lanjutkan')
    expect(page()).toContain(NOTICE)
    expect(page()).toContain('Diperbarui tiap detik')
    expect(region('Jarak dari alat').textContent).toContain('Tidak terdeteksi')
    expect(counters()).toEqual(['0:00', '0:02', '0:02'])
    expect(log()[0]).toContain('14.18.03')
  })
  test('a value in a paused chart can still be chosen', () => {
    render(<RadarScreen source={handSource([walking(0)]).source} />)
    press('Jeda')
    fireEvent.pointerMove(within(region('Gerakan per zona')).getByRole('img'), { pointerType: 'mouse', clientX: 0 })
    expect(readout('Gerakan per zona')).toBe('Zona 0: energi 5, batas 50')
  })
  test('ends with the visit, and a new visit counts from 0', () => {
    const { source, give } = handSource([walking(0)])
    const { unmount } = render(<RadarScreen source={source} />)
    give(walking(1))
    press('Jeda')
    unmount()
    render(<RadarScreen source={source} />)
    expect(screen.getByRole('button', { name: 'Jeda' })).toBeTruthy()
    expect(counters()).toEqual(['0:00', '0:00', '0:00'])
  })
})

test('one listener in strict mode, each second counts once, and none is left', () => {
  const { source, listeners, give } = handSource([walking(0)])
  const { unmount } = render(
    <StrictMode>
      <RadarScreen source={source} />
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
      <RadarScreen source={source} />
    </div>
  )
  const { rerender } = render(view(1))
  readLimits.mockClear()
  rerender(view(2))
  expect(readLimits).not.toHaveBeenCalled()
})

describe('in the app, with the sample', () => {
  const view = (shown: Page) => (
    <SignedInScreen
      page={shown}
      deviceId="aura-01"
      email="member@example.com"
      connection="reconnecting"
      connectedAt={null}
      device={initialDeviceState}
      command={null}
      settings={null}
      theme="system"
      now={T0}
      onAc={() => {}}
      onSetting={() => {}}
      onTheme={() => {}}
      onLogout={() => {}}
    />
  )

  test('it is alive without the device, and says that it is a sample', () => {
    render(view('radar'))
    expect(page()).toContain(NOTICE)
    const label = () => within(region('Gerakan per zona')).getByRole('img').getAttribute('aria-label')
    const before = label()
    act(() => vi.advanceTimersByTime(5000))
    expect(label()).not.toBe(before)
  })
  test('after a sleep it is complete at once, and counts 2 s for it', () => {
    render(view('radar'))
    act(() => vi.advanceTimersByTime(1000))
    vi.setSystemTime(T0 + 600_000)
    act(() => vi.advanceTimersByTime(1000))
    // 2 minutes of light without a gap, from the left end of the chart to the right end.
    const line = region('Cahaya (lux)').querySelector('[data-slot="line"]')!.getAttribute('d')!
    expect(line.match(/M/g)).toHaveLength(1)
    expect(line.match(/L/g)!.length).toBeGreaterThanOrEqual(118)
    expect(log()).toHaveLength(4)
    const total = counters().reduce((sum, time) => sum + Number(time!.split(':')[0]) * 60 + Number(time!.split(':')[1]), 0)
    expect(total).toBe(3)
  })
  test('no radar value is in the live region', () => {
    render(view('radar'))
    const live = screen.getByRole('status').textContent
    act(() => vi.advanceTimersByTime(95_000))
    expect(screen.getByRole('status').textContent).toBe(live)
    expect(document.querySelectorAll('[aria-live], [role="status"], [role="alert"], [role="log"]')).toHaveLength(1)
  })
  test('leaving the page leaves no timer', () => {
    // jsdom has short tasks of its own after a change of the focus. They end within 100 ms.
    const timers = () => {
      act(() => vi.advanceTimersByTime(100))
      return vi.getTimerCount()
    }
    const { rerender } = render(view('settings'))
    expect(timers()).toBe(0)
    rerender(view('radar'))
    expect(timers()).toBe(1)
    rerender(view('settings'))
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
