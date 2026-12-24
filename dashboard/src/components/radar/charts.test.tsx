import { act, cleanup, fireEvent, render, screen } from '@testing-library/react'
import { afterEach, beforeEach, describe, expect, test, vi } from 'vitest'
import type { TimePoint } from '@/radar/types.ts'
import { formatSecond } from '@/text/format.ts'
import { DistanceLine } from '../distance-line.tsx'
import { TimeChart } from './time-chart.tsx'
import { ZoneChart } from './zone-chart.tsx'

const LEFT = 100
const T0 = new Date(2026, 11, 23, 14, 18, 7).getTime()
const ENERGY = [7, 5, 9, 5, 16, 53, 86, 44, 7]
const LIMITS = [0, 0, 40, 30, 20, 15, 15, 15, 15]
const STRONGEST = 'Terkuat di zona 6: energi 86, batas 15'

// 394 px: 40 px for each zone, and the first one starts at 34.
beforeEach(() => {
  vi.spyOn(Element.prototype, 'getBoundingClientRect').mockReturnValue(new DOMRect(LEFT, 0, 394, 158))
})
afterEach(() => {
  cleanup()
  vi.restoreAllMocks()
})

const all = (slot: string) => [...document.querySelectorAll(`[data-slot="${slot}"]`)]
const one = (slot: string) => all(slot)[0] ?? null
const readout = () => one('readout')?.textContent
const chart = () => screen.getByRole('img')
const zones = (slot: string) => all(slot).map((dot) => Number(dot.getAttribute('data-zone')))
const zoneAt = (zone: number) => LEFT + 34 + 40 * zone + 20

const mouse = (clientX: number) => ({ pointerType: 'mouse', pointerId: 1, clientX, clientY: 50 })
const finger = (clientX: number, clientY = 50) => ({ pointerType: 'touch', pointerId: 2, clientX, clientY })
function tap(element: Element, clientX: number) {
  fireEvent.pointerDown(element, finger(clientX))
  fireEvent.pointerUp(element, finger(clientX, 54))
  fireEvent.pointerOut(element, finger(clientX, 54))
}

describe('zone chart', () => {
  const zoneChart = (energy: number[] | null = ENERGY, limits: number[] | null = LIMITS) => (
    <ZoneChart id="move" title="Gerakan per zona" energy={energy} limits={limits} />
  )

  test('the strongest zone, a filled dot where something is detected, and the limits', () => {
    render(zoneChart())
    expect(screen.getByRole('region', { name: 'Gerakan per zona' })).toBeTruthy()
    expect(readout()).toBe(STRONGEST)
    expect(zones('detected')).toEqual([5, 6, 7])
    expect(zones('not-detected')).toEqual([0, 1, 2, 3, 4, 8])
    expect(one('limit')?.getAttribute('stroke-dasharray')).toBeTruthy()
    expect(one('limit')?.getAttribute('d')).toMatch(/^M134 /)
  })

  test('the label has all energies with their limits', () => {
    render(zoneChart())
    const label = chart().getAttribute('aria-label')!
    expect(label).toContain('Gerakan per zona')
    expect(label).toContain('Zona 0: energi 7, tidak dipakai')
    ENERGY.slice(2).forEach((energy, index) =>
      expect(label).toContain(`Zona ${index + 2}: energi ${energy}, batas ${LIMITS[index + 2]}`),
    )
  })

  test('without a frame: the grid and the limits, no values', () => {
    render(zoneChart())
    const height = chart().getAttribute('height')
    cleanup()
    render(zoneChart(null))
    expect(readout()).toBe('Belum ada data')
    expect(chart().getAttribute('aria-label')).toBe('Gerakan per zona. Belum ada data')
    expect(chart().getAttribute('height')).toBe(height)
    expect(one('limit')).not.toBeNull()
    expect([...all('energy'), ...all('detected'), ...all('not-detected')]).toEqual([])
    fireEvent.pointerMove(chart(), mouse(zoneAt(3)))
    expect(one('crosshair')).toBeNull()
  })

  test('limits that nobody knows: no line, nothing detected, and no word about a limit', () => {
    render(zoneChart(ENERGY, null))
    expect(readout()).toBe('Terkuat di zona 6: energi 86')
    expect(chart().getAttribute('aria-label')).toBe(
      `Gerakan per zona. ${ENERGY.map((energy, zone) => `Zona ${zone}: energi ${energy}`).join('. ')}`,
    )
    expect(one('energy')).not.toBeNull()
    expect(one('limit')).toBeNull()
    expect(zones('detected')).toEqual([])
    expect(zones('not-detected')).toEqual([0, 1, 2, 3, 4, 5, 6, 7, 8])
    fireEvent.pointerMove(chart(), mouse(zoneAt(0)))
    expect(readout()).toBe('Zona 0: energi 7')
  })

  test('the legend names only what the chart can show', () => {
    const { rerender } = render(zoneChart())
    const names = () => ['Energi', 'Batas', 'Terdeteksi'].filter((name) => screen.queryByText(name) !== null)
    expect(names()).toEqual(['Energi', 'Batas', 'Terdeteksi'])
    rerender(zoneChart(ENERGY, null))
    expect(names()).toEqual(['Energi'])
  })

  test('without energies and without limits there is only the grid', () => {
    render(zoneChart(null, null))
    expect(readout()).toBe('Belum ada data')
    expect(chart().querySelectorAll('[data-slot]')).toHaveLength(0)
  })

  test('a mouse chooses until it leaves', () => {
    render(zoneChart())
    fireEvent.pointerMove(chart(), mouse(zoneAt(3)))
    expect(readout()).toBe('Zona 3: energi 5, batas 30')
    expect(one('crosshair')?.getAttribute('d')).toMatch(/^M174 /)
    fireEvent.pointerMove(chart(), mouse(zoneAt(0)))
    expect(readout()).toBe('Zona 0: energi 7, tidak dipakai')
    fireEvent.pointerOut(chart(), mouse(0))
    expect(readout()).toBe(STRONGEST)
    expect(one('crosshair')).toBeNull()
  })

  test('a tapped zone stays, with the newest energy, until a tap outside', () => {
    const { rerender } = render(zoneChart())
    fireEvent.pointerDown(chart(), finger(zoneAt(3)))
    expect(readout()).toBe(STRONGEST)
    fireEvent.pointerUp(chart(), finger(zoneAt(3)))
    fireEvent.pointerOut(chart(), finger(zoneAt(3)))
    expect(readout()).toBe('Zona 3: energi 5, batas 30')

    // The mouse events that a browser makes up after a tap.
    fireEvent.mouseMove(chart())
    fireEvent.mouseDown(chart())
    fireEvent.click(chart())
    fireEvent.mouseOut(chart())
    fireEvent.pointerOut(chart(), mouse(0))
    expect(readout()).toBe('Zona 3: energi 5, batas 30')

    rerender(zoneChart(ENERGY.with(3, 12)))
    expect(readout()).toBe('Zona 3: energi 12, batas 30')

    tap(chart(), zoneAt(4))
    expect(readout()).toBe('Zona 4: energi 16, batas 20')
    tap(document.body, 5)
    expect(readout()).toBe(STRONGEST)
  })

  test('scrolling chooses nothing and removes nothing', () => {
    render(zoneChart())
    fireEvent.pointerDown(chart(), finger(zoneAt(3)))
    fireEvent.pointerMove(chart(), finger(zoneAt(3), 80))
    fireEvent.pointerCancel(chart(), finger(zoneAt(3), 80))
    fireEvent.pointerOut(chart(), finger(zoneAt(3), 80))
    expect(readout()).toBe(STRONGEST)

    // A swipe to the side is not taken by the browser, so it ends in pointerup.
    fireEvent.pointerDown(chart(), finger(zoneAt(1)))
    fireEvent.pointerUp(chart(), finger(zoneAt(5)))
    expect(readout()).toBe(STRONGEST)

    tap(chart(), zoneAt(2))
    fireEvent.pointerDown(chart(), finger(zoneAt(7)))
    fireEvent.pointerCancel(chart(), finger(zoneAt(7), 80))
    fireEvent.pointerDown(document.body, finger(5))
    fireEvent.pointerCancel(document.body, finger(5, 80))
    expect(readout()).toBe('Zona 2: energi 9, batas 40')
  })

  test('a tap in another chart removes the value here', () => {
    render(
      <>
        {zoneChart()}
        <ZoneChart id="still" title="Orang diam per zona" energy={ENERGY} limits={LIMITS} />
      </>,
    )
    const [first, second] = screen.getAllByRole('img')
    tap(first!, zoneAt(3))
    tap(second!, zoneAt(4))
    expect(all('readout').map((line) => line.textContent)).toEqual([STRONGEST, 'Zona 4: energi 16, batas 20'])
  })

  test('listens on the document only while a tapped value is shown', () => {
    const add = vi.spyOn(document, 'addEventListener')
    const remove = vi.spyOn(document, 'removeEventListener')
    // React listens for selectionchange on the document, which is not ours.
    const names = (spy: { mock: { calls: unknown[][] } }) =>
      spy.mock.calls.map(([name]) => String(name)).filter((name) => name.startsWith('pointer'))
    const { unmount } = render(zoneChart())
    fireEvent.pointerMove(chart(), mouse(zoneAt(3)))
    expect(names(add)).toEqual([])
    tap(chart(), zoneAt(3))
    expect(names(add)).toHaveLength(3)
    unmount()
    expect(names(remove)).toEqual(names(add))
  })
})

describe('time chart', () => {
  const seconds = (count: number, value: (secondsAgo: number) => number | null, now = T0): TimePoint[] =>
    Array.from({ length: count }, (_, index) => ({
      at: now - (count - 1 - index) * 1000,
      ok: true,
      value: value(count - 1 - index),
    }))
  const distance = (points: TimePoint[], live = true) => (
    <TimeChart id="distance" title="Jarak (meter)" unit="distance" points={points} live={live} />
  )
  const lux = (points: TimePoint[], live = true) => (
    <TimeChart id="lux" title="Cahaya (lux)" unit="lux" points={points} live={live} />
  )
  /** The radar gave nothing in these seconds. */
  const broken = (points: TimePoint[], from: number, to = from) =>
    points.map((point) =>
      point.at >= T0 - from * 1000 && point.at <= T0 - to * 1000 ? { ...point, ok: false, value: null } : point,
    )
  const pieces = () => one('line')?.getAttribute('d')?.match(/M/g)?.length
  // 352 px for 120 s, from 34 to 386.
  const ago = (secondsAgo: number) => LEFT + 386 - (secondsAgo / 120) * 352
  const axis = () => [...chart().querySelectorAll('text')].map((label) => label.textContent)

  test('the value now, the axis, and the range in the label', () => {
    render(distance(seconds(120, (s) => (s === 5 ? 195 : 441))))
    expect(readout()).toBe('Sekarang: 4,41 m')
    expect(axis()).toEqual(['6', '3', '0'])
    expect(one('newest')?.getAttribute('cx')).toBe('386')
    expect(chart().getAttribute('aria-label')).toBe(
      'Jarak (meter). Sekarang: 4,41 m. 2 menit terakhir: paling kecil 1,95 m, paling besar 4,41 m',
    )
  })

  test('nothing detected: a gap in the line, and no dot at the end', () => {
    render(distance(seconds(60, (s) => (s < 3 || (s > 20 && s < 30) ? null : 300))))
    expect(readout()).toBe('Sekarang: tidak ada yang terdeteksi')
    expect(one('line')?.getAttribute('d')?.match(/M/g)).toHaveLength(2)
    expect(one('newest')).toBeNull()
  })

  test('a short history starts in the middle', () => {
    render(distance(seconds(61, () => 300)))
    expect(one('line')?.getAttribute('d')).toMatch(/^M210 60L/)
  })

  test('the lux axis grows with the light', () => {
    const { rerender } = render(lux(seconds(3, () => 122)))
    expect(readout()).toBe('Sekarang: 122 lux, tertinggi: 122 lux')
    expect(axis()).toEqual(['200', '100', '0'])
    rerender(lux(seconds(3, () => 3000)))
    expect(axis()).toEqual(['5.000', '2.500', '0'])
  })

  test('no points: the same height, and no values', () => {
    render(distance([]))
    expect(readout()).toBe('Belum ada data')
    expect(chart().getAttribute('height')).toBe('122')
    expect(one('line')).toBeNull()
    fireEvent.pointerMove(chart(), mouse(ago(10)))
    expect(readout()).toBe('Belum ada data')
  })

  test('a tapped moment keeps its time, moves left, and goes away after 2 minutes', () => {
    const { rerender } = render(distance(seconds(120, (s) => (s === 30 ? 195 : 441))))
    tap(chart(), ago(30))
    const chosen = `${formatSecond(T0 - 30_000)}: 1,95 m`
    const place = () => Number(one('crosshair')?.getAttribute('d')?.match(/^M([\d.]+)/)?.[1])
    expect(readout()).toBe(chosen)
    const before = place()

    rerender(distance(seconds(120, (s) => (s === 40 ? 195 : 441), T0 + 10_000)))
    expect(readout()).toBe(chosen)
    expect(place()).toBeLessThan(before)

    act(() => rerender(distance(seconds(120, () => 441, T0 + 100_000))))
    expect(readout()).toBe('Sekarang: 4,41 m')
    expect(one('crosshair')).toBeNull()
    // It is really gone, and not only hidden: the same moment does not come back.
    rerender(distance(seconds(120, (s) => (s === 30 ? 195 : 441))))
    expect(readout()).toBe('Sekarang: 4,41 m')
  })

  test('a moment without a value can be chosen too', () => {
    render(distance(seconds(120, (s) => (s === 30 ? null : 441))))
    fireEvent.pointerMove(chart(), mouse(ago(30)))
    expect(readout()).toBe(`${formatSecond(T0 - 30_000)}: tidak ada yang terdeteksi`)
  })

  test('the radar gave nothing: "no data" and never "nothing detected"', () => {
    render(distance(broken(seconds(120, () => 441), 30)))
    fireEvent.pointerMove(chart(), mouse(ago(30)))
    expect(readout()).toBe(`${formatSecond(T0 - 30_000)}: belum ada data`)
    cleanup()
    render(distance(broken(seconds(120, () => 441), 5, 0)))
    expect(readout()).toBe('Sekarang: belum ada data')
    expect(chart().getAttribute('aria-label')).toMatch(/^Jarak \(meter\)\. Sekarang: belum ada data\. /)
    expect(one('newest')).toBeNull()
  })

  test('a gap where the radar gave nothing', () => {
    render(distance(broken(seconds(60, () => 300), 30)))
    expect(pieces()).toBe(2)
  })

  test('a line over 3 seconds without a message, and a gap over more', () => {
    const at = (...times: number[]) => times.map((time) => ({ at: T0 + time, ok: true, value: 300 }))
    const { rerender } = render(distance(at(0, 1000, 4000, 5000)))
    expect(pieces()).toBe(1)
    rerender(distance(at(0, 1000, 4001, 5000)))
    expect(pieces()).toBe(2)
  })

  test('light: the highest value of the 2 minutes, but not for a chosen moment', () => {
    const { rerender } = render(lux(seconds(120, (s) => (s === 40 ? 1234 : 120))))
    expect(readout()).toBe('Sekarang: 120 lux, tertinggi: 1.234 lux')
    expect(chart().getAttribute('aria-label')).toContain('Sekarang: 120 lux, tertinggi: 1.234 lux. ')
    // "2.000" on the axis is wider, so this chart starts at 51 and not at 34.
    fireEvent.pointerMove(chart(), mouse(LEFT + 386 - (30 / 120) * 335))
    expect(readout()).toBe(`${formatSecond(T0 - 30_000)}: 120 lux`)
    fireEvent.pointerOut(chart(), mouse(0))

    rerender(lux(seconds(120, (s) => (s === 0 ? null : s === 40 ? 1234 : 120))))
    expect(readout()).toBe('Sekarang: belum ada data, tertinggi: 1.234 lux')
    rerender(lux(seconds(120, () => null)))
    expect(readout()).toBe('Sekarang: belum ada data')
  })

  test('the light text may use two lines, and the room for them is always there', () => {
    const { rerender } = render(lux([]))
    const classes = () => [...one('readout')!.classList]
    const empty = classes()
    expect(empty).toContain('min-h-10')
    expect(empty).not.toContain('truncate')
    rerender(lux(seconds(3, () => 100_000)))
    expect(classes()).toEqual(empty)
    rerender(distance([]))
    expect(classes()).toContain('truncate')
  })

  test('old data: times instead of "now", and a muted dot', () => {
    const time = formatSecond(T0)
    const ends = () => [...chart().nextElementSibling!.children].map((end) => end.textContent)
    const { rerender } = render(distance(seconds(120, () => 441)))
    expect(ends()).toEqual(['2 menit lalu', 'Sekarang'])
    expect(one('newest')?.classList.contains('fill-primary')).toBe(true)

    rerender(distance(seconds(120, () => 441), false))
    expect(readout()).toBe(`${time}: 4,41 m`)
    expect(chart().getAttribute('aria-label')).toContain(`Jarak (meter). ${time}: 4,41 m. `)
    expect(ends()).toEqual([formatSecond(T0 - 120_000), time])
    expect(one('newest')?.classList.contains('fill-muted-foreground')).toBe(true)
    expect(one('newest')?.classList.contains('fill-primary')).toBe(false)
    expect(document.body.innerHTML).not.toContain('Sekarang')

    rerender(lux(seconds(120, (s) => (s === 40 ? 1234 : 120)), false))
    expect(readout()).toBe(`${time}: 120 lux, tertinggi: 1.234 lux`)
    expect(document.body.innerHTML).not.toContain('Sekarang')
  })

  test('no points: "no data", also when nothing is live', () => {
    render(lux([], false))
    expect(readout()).toBe('Belum ada data')
    expect(chart().getAttribute('aria-label')).toBe('Cahaya (lux). Belum ada data')
  })
})

test('the width is watched only while the chart is there', () => {
  const observe = vi.spyOn(ResizeObserver.prototype, 'observe')
  const disconnect = vi.spyOn(ResizeObserver.prototype, 'disconnect')
  const { unmount } = render(<ZoneChart id="move" title="Gerakan" energy={ENERGY} limits={LIMITS} />)
  expect(observe).toHaveBeenCalledTimes(1)
  expect(disconnect).not.toHaveBeenCalled()
  unmount()
  expect(disconnect).toHaveBeenCalledTimes(1)
})

test('a new width draws the chart again', () => {
  let resize = () => {}
  vi.stubGlobal('ResizeObserver', class {
    constructor(callback: () => void) {
      resize = callback
    }
    observe() {}
    disconnect() {}
  })
  render(<ZoneChart id="move" title="Gerakan" energy={ENERGY} limits={LIMITS} />)
  const last = () => document.querySelector('[data-zone="8"]')?.getAttribute('cx')
  expect(last()).toBe('374')
  vi.mocked(Element.prototype.getBoundingClientRect).mockReturnValue(new DOMRect(LEFT, 0, 214, 158))
  act(() => resize())
  expect(last()).toBe('204')
  vi.unstubAllGlobals()
})

test('the distance line has no dot without a distance', () => {
  const { rerender } = render(<DistanceLine distanceCm={300} live />)
  expect(one('dot')?.getAttribute('style')).toContain('50%')
  rerender(<DistanceLine distanceCm={null} live />)
  expect(one('distance-line')).not.toBeNull()
  expect(one('dot')).toBeNull()
})
