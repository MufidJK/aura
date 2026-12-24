import type { Locator, Page } from '@playwright/test'
import { acPanel, drawnColors, expect, goTo, logIn, test, tokenColor } from './fixtures.ts'

/** Longer than the shortest time between two requests, 5 s: a second request would come in this time. */
const NO_REQUEST_MS = 6000
const REQUEST = { topic: 'aura/aura-01/cmd', type: 'radar_live' }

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

const box = (page: Page) => page.locator('[data-slot=radar-state]')
const now = (page: Page) => page.getByRole('region', { name: 'Jarak dari alat' })
const dot = (page: Page) => page.locator('[data-slot=distance-line] [data-slot=dot]')
const events = (page: Page) => page.getByRole('region', { name: 'Kejadian terakhir' }).getByRole('listitem')

const expectLive = async (page: Page) => {
  await expect(page.getByText('Diperbarui tiap detik')).toBeVisible()
  await expect(readout(page, 'Orang diam per zona')).toHaveText(/^Terkuat di zona/)
  await expect(box(page)).toHaveCount(0)
}

const expectNoZones = async (page: Page) => {
  for (const title of ['Gerakan per zona', 'Orang diam per zona']) {
    await expect(readout(page, title)).toHaveText('Belum ada data')
    await expect(chart(page, title).locator('[data-slot=energy], circle')).toHaveCount(0)
  }
}

const expectNoDistance = async (page: Page) => {
  await expect(now(page).getByText('Belum ada data')).toBeVisible()
  await expect(dot(page)).toHaveCount(0)
}

/** There were numbers and none comes now: what is left has its time. */
async function expectNothingLooksLive(page: Page) {
  await expect(page.getByText(/^Data terakhir \d\d\.\d\d\.\d\d$/)).toBeVisible()
  await expectNoDistance(page)
  await expectNoZones(page)
  await expect(readout(page, 'Jarak (meter)')).toHaveText(/^\d\d\.\d\d\.\d\d: 1,80 m$/)
  await expect(readout(page, 'Cahaya (lux)')).toHaveText(/^\d\d\.\d\d\.\d\d: 120 lux, tertinggi: 120 lux$/)
  await expect(page.getByRole('main').getByText(/Sekarang|Diperbarui tiap detik/)).toHaveCount(0)
}

test('the page has its own address, and shows what the device sends', async ({ page, home }) => {
  home.simulator.setRandom(() => 0.5)
  await logIn(page)
  await goTo(page, 'Radar')
  for (const visit of ['opened', 'refreshed']) {
    if (visit === 'refreshed') await page.reload()
    await expect(page, visit).toHaveURL(/#radar$/)
    await expect(page.getByRole('heading', { level: 1, name: 'Radar' }), visit).toBeFocused()
    await expectLive(page)
    await expect(now(page).getByText('1,80', { exact: true }), visit).toBeVisible()
    await expect(dot(page), visit).toHaveCount(1)
    await expect(readout(page, 'Cahaya (lux)'), visit).toHaveText('Sekarang: 120 lux, tertinggi: 120 lux')
    await expect(page.getByText(/contoh/i), visit).toHaveCount(0)
  }
  home.simulator.changeDistance(120)
  await expect(now(page).getByText('3,00', { exact: true })).toBeVisible()
})

test('the page is alive, and a pause stops all of it', async ({ page, home }) => {
  void home
  await logIn(page)
  await goTo(page, 'Radar')
  await expectLive(page)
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
  // On purpose: new frames come in this time, and none is shown.
  await page.waitForTimeout(4000)
  expect(await drawn()).toBe(paused)

  await page.getByRole('button', { name: 'Lanjutkan' }).click()
  await expect(page.getByText('Diperbarui tiap detik')).toBeVisible()
  // At once, and with the time of the pause: frames come once per second, so up to 2 s are not here yet.
  const resumed = await countedSeconds(page)
  expect(resumed).toBeGreaterThanOrEqual(counted + 2)
  await expect.poll(() => countedSeconds(page)).toBeGreaterThan(resumed)
})

test('a pointer on a zone chart shows that zone until it leaves', async ({ page, home, hasTouch }) => {
  test.skip(hasTouch, 'a phone has no pointer')
  home.simulator.setRandom(() => 0.5)
  await logIn(page)
  await goTo(page, 'Radar')
  const title = 'Orang diam per zona'
  const svg = chart(page, title)
  const line = readout(page, title)
  await expect(line).toHaveText(/^Terkuat di zona 2: energi \d+, batas 40$/)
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
  home.simulator.setRandom(() => 0.5)
  await logIn(page)
  await goTo(page, 'Radar')
  const title = 'Orang diam per zona'
  const svg = chart(page, title)
  const line = readout(page, title)
  await expect(line).toHaveText(/^Terkuat di zona 2:/)

  await svg.tap({ position: await placeOf(svg, 6) })
  await expect(line).toHaveText(/^Zona 6: energi \d+, batas 20$/)
  // The finger is gone and a new frame comes: the zone stays, with its new value.
  const before = await svg.getAttribute('aria-label')
  home.simulator.changeDistance(225)
  await expect(svg).not.toHaveAttribute('aria-label', before!)
  await expect(line).toHaveText(/^Zona 6: energi \d+, batas 20$/)
  await expect(svg.locator('[data-slot=crosshair]')).toHaveCount(1)

  await page.getByRole('heading', { level: 1, name: 'Radar' }).tap()
  await expect(line).toHaveText(/^Terkuat di zona 5:/)
  await expect(svg.locator('[data-slot=crosshair]')).toHaveCount(0)
  await expectOnline(page)
})

test('a detected zone has a filled dot, and the line and the limit have their own colors', async ({ page, home }) => {
  home.simulator.setRandom(() => 0.5)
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

test('the device is asked only while the page is open', async ({ page, home, published }) => {
  await logIn(page)
  const connections = home.broker.connectionAttempts()
  await goTo(page, 'Pengaturan')
  await expect(page.getByRole('heading', { level: 1, name: 'Pengaturan' })).toBeVisible()
  await goTo(page, 'Kamar')
  await expect(acPanel(page)).toBeVisible()
  expect(published).toEqual([])

  await goTo(page, 'Radar')
  await expect.poll(() => published).toEqual([REQUEST])
  await expectLive(page)
  await page.getByRole('button', { name: 'Jeda' }).click()
  await page.getByRole('button', { name: 'Lanjutkan' }).click()

  // On purpose: this is the time in which nothing may come.
  await goTo(page, 'Kamar')
  await page.waitForTimeout(NO_REQUEST_MS / 2)
  await goTo(page, 'Pengaturan')
  await page.waitForTimeout(NO_REQUEST_MS / 2)
  expect(published).toEqual([REQUEST])

  await goTo(page, 'Radar')
  await expect.poll(() => published).toEqual([REQUEST, REQUEST])
  // The broker ends the connection after a publish that is not allowed, and the page would come back.
  expect(home.broker.connectionAttempts()).toBe(connections)
})

test('a request for radar data does not hold up the AC', async ({ page, home, published }) => {
  await logIn(page)
  // The request gets no answer, so it is still waiting when the AC button is pressed.
  home.simulator.toggleSilent()
  await goTo(page, 'Radar')
  await expect.poll(() => published).toEqual([REQUEST])
  await goTo(page, 'Kamar')
  const buttons = acPanel(page).getByRole('button')
  await expect(buttons).toHaveText(['Nyalakan AC', 'Matikan AC'])
  await expect(acPanel(page).locator('[aria-disabled=true]')).toHaveCount(0)

  home.simulator.toggleSilent()
  await buttons.filter({ hasText: 'Matikan AC' }).click()
  await expect(acPanel(page).getByText('Perintah sudah dikirim ke AC.')).toBeVisible()
  await expect(acPanel(page).getByRole('heading', { name: 'AC mati' })).toBeVisible()
  expect(published).toEqual([REQUEST, { topic: 'aura/aura-01/cmd', type: 'ac_set' }])
})

test('the charts are still there after a visit to another page', async ({ page, home }) => {
  await logIn(page)
  await goTo(page, 'Radar')
  const line = chart(page, 'Cahaya (lux)').locator('[data-slot=line]')
  const points = async () => (await line.getAttribute('d'))!.match(/[ML]/g)!.length
  await expect.poll(points, { timeout: 10_000 }).toBeGreaterThanOrEqual(4)
  // Nothing new comes, so what the page shows later is from before.
  home.setTicking(false)
  const before = await points()
  await goTo(page, 'Kamar')
  await expect(acPanel(page)).toBeVisible()
  await goTo(page, 'Radar')
  expect(await points()).toBeGreaterThanOrEqual(before)
})

test.describe('firmware from before the live data', () => {
  test.use({ oldFirmware: true })

  test('says that the device needs an update, and asks for nothing', async ({ page, home, published }) => {
    void home
    await logIn(page)
    await goTo(page, 'Radar')
    await expect(box(page)).toContainText('Alat perlu diperbarui', { timeout: 10_000 })
    await expect(page.getByRole('main').getByText('Belum ada data', { exact: true }).first()).toBeVisible()
    await expectNoDistance(page)
    await expectNoZones(page)
    // On purpose: this is the time in which nothing may come.
    await page.waitForTimeout(1000)
    expect(published).toEqual([])
    await goTo(page, 'Kamar')
    await expect(page.getByText('Belum ada kejadian sejak halaman dibuka.')).toBeVisible()
    await expect(events(page)).toHaveCount(0)
  })
})

test('a device that refuses is not asked again until the page is opened again', async ({ page, home, published }) => {
  await logIn(page)
  // Other firmware, while the broker still has the old `radar/setup`: the message that deletes it is not sent.
  home.simulator.toggleOldFirmware(home.now())
  await goTo(page, 'Radar')
  await expect(box(page)).toContainText('Alat perlu diperbarui')
  // On purpose: this is the time in which nothing may come.
  await page.waitForTimeout(NO_REQUEST_MS)
  expect(published).toEqual([REQUEST])
  await expect(box(page)).toContainText('Alat perlu diperbarui')

  await goTo(page, 'Kamar')
  await goTo(page, 'Radar')
  await expect.poll(() => published).toEqual([REQUEST, REQUEST])
})

test('a radar in error, and energies that are missing', async ({ page, home }) => {
  home.simulator.setRandom(() => 0.5)
  await logIn(page)
  await goTo(page, 'Radar')
  await expectLive(page)

  home.send(home.simulator.toggleRadarError(home.now()))
  await expect(box(page)).toContainText('Radar bermasalah')
  await expectNoDistance(page)
  await expectNoZones(page)
  await expect(readout(page, 'Jarak (meter)')).toHaveText('Sekarang: belum ada data')
  await expect(chart(page, 'Jarak (meter)').locator('[data-slot=newest]')).toHaveCount(0)
  // The app draws no value of a frame in error, also not its light.
  await expect(readout(page, 'Cahaya (lux)')).toHaveText('Sekarang: belum ada data, tertinggi: 120 lux')

  home.send(home.simulator.toggleRadarError(home.now()))
  await expectLive(page)
  home.simulator.toggleEnergies()
  await expect(box(page)).toContainText('Energi per zona belum ada')
  await expectNoZones(page)
  await expect(now(page).getByText('1,80', { exact: true })).toBeVisible()
  await expect(dot(page)).toHaveCount(1)
  await expect(readout(page, 'Jarak (meter)')).toHaveText('Sekarang: 1,80 m')
})

test('no old number looks live when the frames or the device stop', async ({ page, home }) => {
  home.simulator.setRandom(() => 0.5)
  await logIn(page)
  await goTo(page, 'Radar')
  await expectLive(page)

  home.setTicking(false)
  await expect(box(page)).toContainText('Menunggu data radar', { timeout: 10_000 })
  await expectNothingLooksLive(page)
  home.setTicking(true)
  await expectLive(page)

  home.loseDevice()
  await expect(page.getByText('Alat offline. Cek listrik dan WiFi alat.')).toBeVisible()
  // At once, and not when the last frame is old. The banner says why, so there is no box.
  await expectNothingLooksLive(page)
  await expect(box(page)).toHaveCount(0)
})
