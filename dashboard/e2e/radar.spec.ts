import type { Locator, Page } from '@playwright/test'
import mqtt from 'mqtt'
import { deviceTopics } from '../src/contract/topics.ts'
import { acPanel, DEV_MEMBER, drawnColors, expect, goTo, logIn, test, tokenColor } from './fixtures.ts'

const STORY_MS = 90_000

/**
 * Stops the date of the page where somebody sits: the sample tells a story of 90 s, and the second
 * decides about every number. The timers go on, so the page still looks for a new second.
 *
 * Always a little in the future. MQTT measures its keepalive in a worker, which has the real clock:
 * after a date in the past it is over at once, and the page is disconnected.
 */
async function stopWhereSomebodySits(page: Page) {
  const at = (Math.floor(Date.now() / STORY_MS) + 1) * STORY_MS + 20_000
  await page.clock.setFixedTime(at)
  return at
}

const expectOnline = (page: Page) => expect(page.getByText('Online', { exact: true })).toBeVisible()

const ZONES = 9
const GUTTER = 34

const chart = (page: Page, title: string) => page.getByRole('region', { name: title }).getByRole('img')
const readout = (page: Page, title: string) => page.getByRole('region', { name: title }).locator('[data-slot=readout]')

/** The middle of a zone, in a zone chart. */
async function placeOf(svg: Locator, zone: number) {
  const { width } = (await svg.boundingBox())!
  return { x: GUTTER + ((width - GUTTER) / ZONES) * (zone + 0.5), y: 80 }
}

/** "0:43" of all three kinds together, in seconds. */
async function countedSeconds(page: Page) {
  const counters = page.getByRole('region', { name: 'Sejak halaman dibuka' }).getByRole('definition')
  await expect(counters).toHaveCount(3)
  const times = await counters.allTextContents()
  return times.reduce((sum, time) => {
    const [minutes, seconds] = time.split(':').map(Number)
    return sum + minutes! * 60 + seconds!
  }, 0)
}

test('the page has its own address, and always says that the data is a sample', async ({ page, home }) => {
  void home
  await logIn(page)
  await goTo(page, 'Radar')
  for (const visit of ['opened', 'refreshed']) {
    if (visit === 'refreshed') await page.reload()
    await expect(page, visit).toHaveURL(/#radar$/)
    await expect(page.getByRole('heading', { level: 1, name: 'Radar' }), visit).toBeFocused()
    await expect(page.getByText('Data contoh'), visit).toBeVisible()
    await expect(page.getByText('Semua angka di bawah dibuat aplikasi.'), visit).toBeVisible()
  }
})

test('the page is alive, and a pause stops all of it', async ({ page, home }) => {
  void home
  await logIn(page)
  await goTo(page, 'Radar')
  // Everything that is drawn: numbers, charts, counters, and the log.
  const drawn = () => page.getByRole('main').innerHTML()
  const start = await countedSeconds(page)
  await expect.poll(() => countedSeconds(page)).toBeGreaterThan(start)
  const lux = await readout(page, 'Cahaya (lux)').textContent()
  // Light changes only a little, so two frames can have the same value.
  await expect(readout(page, 'Cahaya (lux)')).not.toHaveText(lux!, { timeout: 15_000 })

  await page.getByRole('button', { name: 'Jeda' }).click()
  // Away from the button, so that nothing is drawn for the pointer later.
  await page.mouse.move(0, 0)
  await expect(page.getByText(/^Dijeda pukul \d\d\.\d\d\.\d\d$/)).toBeVisible()
  const paused = await drawn()
  const counted = await countedSeconds(page)
  // On purpose: three new frames come in this time, and none is shown.
  await page.waitForTimeout(3000)
  expect(await drawn()).toBe(paused)

  await page.getByRole('button', { name: 'Lanjutkan' }).click()
  await expect(page.getByText('Diperbarui tiap detik')).toBeVisible()
  // At once, and with the time of the pause.
  const resumed = await countedSeconds(page)
  expect(resumed).toBeGreaterThanOrEqual(counted + 3)
  await expect.poll(() => countedSeconds(page)).toBeGreaterThan(resumed)
})

test('a pointer on a zone chart shows that zone until it leaves', async ({ page, home, hasTouch }) => {
  test.skip(hasTouch, 'a phone has no pointer')
  void home
  await stopWhereSomebodySits(page)
  await logIn(page)
  await goTo(page, 'Radar')
  const title = 'Orang diam per zona'
  const svg = chart(page, title)
  const line = readout(page, title)
  await expect(line).toHaveText(/^Terkuat di zona [23]: energi \d+, batas 40$/)
  const strongest = (await line.textContent())!

  for (const [zone, limit] of [[0, 'tidak dipakai'], [3, 'batas 40'], [8, 'batas 20']] as const) {
    await svg.hover({ position: await placeOf(svg, zone) })
    await expect(line).toHaveText(new RegExp(`^Zona ${zone}: energi \\d+, ${limit}$`))
    // The same values as in the words for a screen reader.
    await expect(svg).toHaveAttribute('aria-label', new RegExp(`${await line.textContent()}(\\.|$)`))
    await expect(svg.locator('[data-slot=crosshair]')).toHaveCount(1)
  }
  await page.mouse.move(0, 0)
  await expect(line).toHaveText(strongest)
  await expect(svg.locator('[data-slot=crosshair]')).toHaveCount(0)
  await expectOnline(page)
})

test('a tapped zone stays until a tap outside', async ({ page, home, hasTouch }) => {
  test.skip(!hasTouch, 'needs a finger')
  void home
  const at = await stopWhereSomebodySits(page)
  await logIn(page)
  await goTo(page, 'Radar')
  const title = 'Orang diam per zona'
  const svg = chart(page, title)
  const line = readout(page, title)
  await expect(line).toHaveText(/^Terkuat di zona [23]:/)

  await svg.tap({ position: await placeOf(svg, 6) })
  await expect(line).toHaveText(/^Zona 6: energi \d+, batas 20$/)
  // The finger is gone and a new frame comes: the zone stays, with its new value.
  const before = await svg.getAttribute('aria-label')
  await page.clock.setFixedTime(at + 1000)
  await expect(svg).not.toHaveAttribute('aria-label', before!)
  await expect(line).toHaveText(/^Zona 6: energi \d+, batas 20$/)
  await expect(svg.locator('[data-slot=crosshair]')).toHaveCount(1)

  await page.getByRole('heading', { level: 1, name: 'Radar' }).tap()
  await expect(line).toHaveText(/^Terkuat di zona [23]:/)
  await expect(svg.locator('[data-slot=crosshair]')).toHaveCount(0)
  await expectOnline(page)
})

test('a detected zone has a filled dot, and the line and the limit have their own colors', async ({ page, home }) => {
  void home
  await stopWhereSomebodySits(page)
  await logIn(page)
  await goTo(page, 'Radar')
  const svg = chart(page, 'Orang diam per zona')
  const primary = await tokenColor(page, 'primary')
  const muted = await tokenColor(page, 'muted-foreground')
  expect(primary).not.toBe(muted)

  // Only the middle: a hollow dot has the main color too, but around it.
  const middleOf = (dot: string) => drawnColors(svg.locator(dot), 2)
  expect((await middleOf('[data-slot=detected][data-zone="2"]')).get(primary) ?? 0).toBe(1)
  expect((await middleOf('[data-slot=detected][data-zone="3"]')).get(primary) ?? 0).toBe(1)
  expect((await middleOf('[data-slot=not-detected][data-zone="8"]')).get(primary) ?? 0).toBe(0)

  // Without the dots, which have the color of the line too. Both lines are thin, so their share is small.
  await svg.locator('circle').evaluateAll((dots) => dots.forEach((dot) => (dot.style.display = 'none')))
  expect((await drawnColors(svg.locator('[data-slot=energy]'))).get(primary) ?? 0).toBeGreaterThan(0.005)
  expect((await drawnColors(svg.locator('[data-slot=limit]'))).get(muted) ?? 0).toBeGreaterThan(0.01)
  await expectOnline(page)
})

test('nothing is published while the page is open', async ({ page, home }) => {
  // Another member, who hears everything. What the device says does not count here.
  const listener = await mqtt.connectAsync(`mqtt://127.0.0.1:${home.broker.mqttPort}`, DEV_MEMBER)
  try {
    const published: string[] = []
    const fromDevice = deviceTopics('aura-01')
    listener.on('message', (topic) => {
      if (!fromDevice.includes(topic)) published.push(topic)
    })
    await listener.subscribeAsync('aura/#', { qos: 1 })
    await logIn(page)
    const connections = home.broker.connectionAttempts()

    await goTo(page, 'Radar')
    await expect(page.getByRole('heading', { level: 1, name: 'Radar' })).toBeVisible()
    await page.getByRole('button', { name: 'Jeda' }).click()
    await page.getByRole('button', { name: 'Lanjutkan' }).click()
    // On purpose: this is the time in which nothing may come.
    await page.waitForTimeout(5000)
    expect(published).toEqual([])
    // The broker ends the connection after a publish that is not allowed, and the page would come back.
    expect(home.broker.connectionAttempts()).toBe(connections)

    // The listener does hear the page.
    await goTo(page, 'Kamar')
    await acPanel(page).getByRole('button', { name: 'Matikan AC' }).click()
    await expect.poll(() => published).toEqual(['aura/aura-01/cmd'])
  } finally {
    await listener.endAsync()
  }
})
