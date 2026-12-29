import { DEV_MEMBER, acPanel, expect, goTo, logIn, overflow, roomAboveBar, test, tokenColor, type Home } from './fixtures.ts'

const HEIGHT = 700
const WIDTHS = [320, 390, 768, 1280]

test('no sideways scrolling, and the bar covers nothing', async ({ page, home }) => {
  await page.goto('/')
  for (const width of WIDTHS) {
    await page.setViewportSize({ width, height: HEIGHT })
    expect(await overflow(page), `login at ${width}`).toBe(0)
  }
  await logIn(page)
  await acPanel(page).getByRole('button', { name: 'Matikan AC' }).click()
  await expect(acPanel(page).getByRole('button', { name: /^Bisa dinyalakan/ })).toBeVisible()
  home.send(home.simulator.toggleSensorError(home.now()))

  for (const name of ['Kamar', 'Tanya', 'Radar', 'Pengaturan'] as const) {
    await goTo(page, name)
    for (const width of WIDTHS) {
      await page.setViewportSize({ width, height: HEIGHT })
      expect(await overflow(page), `${name} at ${width}`).toBe(0)
      expect(await roomAboveBar(page), `${name} at ${width}`).toBeGreaterThanOrEqual(0)
      await expect(page.getByRole('navigation', { name: 'Halaman' })).toHaveCount(1)
    }
  }
})

// The login page, so that the strip is also there without a login.
test('nothing is drawn behind the clock of a phone', async ({ page }) => {
  const height = 300
  await page.setViewportSize({ width: page.viewportSize()!.width, height })
  await page.goto('/')
  await expect(page.getByRole('button', { name: 'Masuk' })).toBeVisible()
  const strip = () =>
    page.evaluate(() => {
      const { height, backgroundColor } = getComputedStyle(document.body, '::before')
      return { height, backgroundColor }
    })
  expect((await strip()).height).toBe('0px')

  // Chromium gives the page the safe area that a phone has for its clock and battery.
  const devtools = await page.context().newCDPSession(page)
  await devtools.send('Emulation.setSafeAreaInsetsOverride', { insets: { top: 40 } })
  await expect.poll(strip).toEqual({ height: '40px', backgroundColor: await tokenColor(page, 'background') })

  // Scrolled, so that the title is where the clock is. Its pixels must not come through the strip.
  await page.getByRole('heading', { level: 1 }).evaluate((title) => {
    document.documentElement.scrollTop += title.getBoundingClientRect().top - 4
  })
  expect((await page.getByRole('heading', { level: 1 }).boundingBox())!.y).toBeLessThan(10)
  // Without the right edge, where a phone shows its scrollbar while the page moves.
  const top = () => page.screenshot({ clip: { x: 0, y: 0, width: page.viewportSize()!.width - 16, height: 40 } })
  const withPage = await top()
  await page.locator('#root').evaluate((root) => (root.style.visibility = 'hidden'))
  expect(withPage.equals(await top()), 'the page shows through the strip').toBe(true)
})

test('each box of the Radar page fits', async ({ page, home }) => {
  const box = page.locator('[data-slot=radar-state]')
  const expectFits = async (title: string) => {
    await expect(box).toContainText(title, { timeout: 10_000 })
    for (const width of WIDTHS) {
      await page.setViewportSize({ width, height: HEIGHT })
      expect(await overflow(page), `${title} at ${width}`).toBe(0)
      expect(await roomAboveBar(page), `${title} at ${width}`).toBeGreaterThanOrEqual(0)
      // It is still this box that was measured, and it is above the numbers.
      await expect(box).toContainText(title)
      const { y, height } = (await box.boundingBox())!
      const numbers = (await page.getByRole('region', { name: 'Jarak dari alat' }).boundingBox())!
      expect(y + height, `${title} at ${width}`).toBeLessThan(numbers.y)
    }
  }

  await logIn(page)
  home.setTicking(false)
  await goTo(page, 'Radar')
  await expectFits('Menunggu data radar')
  home.setTicking(true)
  home.send(home.simulator.toggleRadarError(home.now()))
  await expectFits('Radar bermasalah')
  home.send(home.simulator.toggleRadarError(home.now()))
  home.simulator.toggleEnergies()
  await expectFits('Energi per zona belum ada')
  // Other firmware needs a restart, so the device connects again.
  home.send([...home.simulator.toggleOldFirmware(home.now()), ...home.simulator.connect(home.now())])
  await expectFits('Alat perlu diperbarui')
})

/** A frame of the device with this light, which the simulated room never has. */
function sendLight(home: Home, lux: number) {
  const zones = Array.from({ length: 9 }, () => 5)
  const body = {
    v: 1,
    ts: Math.floor(home.now() / 1000),
    ok: true,
    target: 'none',
    moving_cm: null,
    still_cm: null,
    move_energy: zones,
    still_energy: zones,
    lux,
    lux_ok: true,
  }
  home.send([{ topic: 'aura/aura-01/radar/live', body, retain: false, qos: 0 }])
}

test('the longest light value is readable and moves nothing', async ({ page, home }) => {
  home.setTicking(false)
  await logIn(page)
  await goTo(page, 'Radar')
  const section = page.getByRole('region', { name: 'Cahaya (lux)' })
  const readout = section.locator('[data-slot=readout]')
  const chart = section.getByRole('img')
  // 420 px is where the readout gets one line instead of two.
  const widths = [320, 390, 419, 420, ...WIDTHS.slice(2)]
  const places = async (lux: number, text: string) => {
    const found: number[] = []
    for (const width of widths) {
      await page.setViewportSize({ width, height: HEIGHT })
      // Again for each width, because a frame is old after 5 s.
      sendLight(home, lux)
      await expect(readout).toHaveText(text)
      const hidden = await readout.evaluate((node) => ({
        sideways: node.scrollWidth - node.clientWidth,
        down: node.scrollHeight - node.clientHeight,
      }))
      expect(hidden, `${text} at ${width}`).toEqual({ sideways: 0, down: 0 })
      expect(await overflow(page), `${text} at ${width}`).toBe(0)
      const [line, picture] = [(await readout.boundingBox())!, (await chart.boundingBox())!]
      expect(line.y + line.height, `${text} at ${width}`).toBeLessThanOrEqual(picture.y)
      // From the top of its own section, so that the place of the page does not count.
      found.push(picture.y - (await section.boundingBox())!.y)
    }
    return found
  }

  const short = await places(5, 'Sekarang: 5 lux, tertinggi: 5 lux')
  expect(await places(100_000, 'Sekarang: 100.000 lux, tertinggi: 100.000 lux')).toEqual(short)
})

test('from login to a command and a setting with the keyboard only', async ({ page, home }) => {
  await page.goto('/')
  const press = (key: string) => page.keyboard.press(key)
  /** Tab until this has the focus, which must be visible and not under the bar. */
  const tabTo = async (role: 'textbox' | 'button' | 'checkbox' | 'link' | 'switch' | 'radio', name: string | RegExp) => {
    const target = page.getByRole(role, { name })
    for (let i = 0; i < 20; i++) {
      if (await target.evaluate((node) => node === document.activeElement)) {
        await expect(target).toHaveCSS('outline-style', 'solid')
        const covered = await target.evaluate((node) => {
          const { left, top, width, height } = node.getBoundingClientRect()
          const hit = document.elementFromPoint(left + width / 2, top + height / 2)
          return !(hit && (node.contains(hit) || hit.contains(node)))
        })
        expect(covered, `${name} is covered`).toBe(false)
        return
      }
      await press('Tab')
    }
    throw new Error(`Tab does not reach ${role} ${name}`)
  }

  await tabTo('textbox', 'Email')
  await page.keyboard.type(DEV_MEMBER.username)
  await press('Tab')
  await expect(page.getByLabel('Kata sandi AURA')).toBeFocused()
  await page.keyboard.type(DEV_MEMBER.password)
  await tabTo('checkbox', 'Ingat perangkat ini')
  await press('Space')
  await tabTo('button', 'Masuk')
  await press('Enter')

  await expect(page.getByRole('heading', { level: 1, name: 'AURA' })).toBeFocused()
  await expect(page.getByText('Online', { exact: true })).toBeVisible()
  await expect(acPanel(page).getByRole('button')).toHaveCount(2)
  await tabTo('button', 'Matikan AC')
  await press('Enter')
  const button = acPanel(page).getByRole('button')
  await expect(button).toHaveText([/^Bisa dinyalakan/])
  // The pressed button is gone. The focus is on the one that is left, also when it is locked.
  await expect(button).toBeFocused()
  await press('Enter')
  home.finishRest()
  await expect(button).toHaveText('Nyalakan AC')
  // Locked for 2 s after the last command. The keyboard does not wait for that by itself.
  await expect(button).not.toHaveAttribute('aria-disabled', 'true')
  await press('Space')
  await expect(acPanel(page).getByRole('heading', { name: 'AC menyala' })).toBeVisible()

  await tabTo('link', 'Pengaturan')
  await press('Enter')
  await expect(page.getByRole('heading', { level: 1, name: 'Pengaturan' })).toBeFocused()
  await tabTo('switch', 'Mode senyap')
  const before = home.simulator.settingsInUse.quiet_mode
  await press('Space')
  await expect.poll(() => home.simulator.settingsInUse.quiet_mode).toBe(!before)
  await tabTo('radio', 'Ikuti perangkat')
  // Held for a moment, like a finger does: Radix chooses only while the key is down.
  await page.keyboard.press('ArrowRight', { delay: 50 })
  await expect(page.getByRole('radio', { name: 'Terang' })).toBeChecked()
  await page.goBack()
  await expect(page.getByRole('heading', { level: 1, name: 'AURA' })).toBeFocused()

  await tabTo('link', 'Radar')
  await press('Enter')
  await expect(page.getByRole('heading', { level: 1, name: 'Radar' })).toBeFocused()
  await tabTo('button', 'Jeda')
  await press('Space')
  await expect(page.getByText(/^Dijeda pukul/)).toBeVisible()
  // The same button with another word, so the focus is still on it.
  await expect(page.getByRole('button', { name: 'Lanjutkan' })).toBeFocused()
  await press('Enter')
  await expect(page.getByRole('button', { name: 'Jeda' })).toBeFocused()
})
