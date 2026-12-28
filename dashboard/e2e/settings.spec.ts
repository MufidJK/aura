import { drawnColors, expect, goTo, logIn, test, tokenColor } from './fixtures.ts'

test('a setting changed here, and one changed on the device', async ({ page, home }) => {
  await logIn(page)
  await goTo(page, 'Pengaturan')
  await expect(page).toHaveURL(/#pengaturan$/)
  const quiet = page.getByRole('switch', { name: 'Mode senyap' })
  const before = home.simulator.settingsInUse

  await quiet.click()
  await expect(page.getByText('Tersimpan di alat. Berlaku untuk semua anggota.').last()).toBeVisible()
  await expect(quiet).toBeChecked({ checked: !before.quiet_mode })
  expect(home.simulator.settingsInUse).toEqual({ ...before, quiet_mode: !before.quiet_mode })

  await page.getByLabel('Matikan AC setelah kamar kosong selama').selectOption('1 jam')
  await expect.poll(() => home.simulator.settingsInUse.empty_timeout_s).toBe(3600)

  home.send(home.simulator.changeSettings({ empty_off: false, empty_timeout_s: 420 }, home.now()))
  await expect(page.getByRole('switch', { name: 'Matikan AC otomatis' })).not.toBeChecked()
  const timeout = page.getByLabel('Matikan AC setelah kamar kosong selama')
  await expect(timeout).toHaveValue('420')
  await expect(timeout).toHaveAttribute('aria-disabled', 'true')
})

test('a switch looks on when it is on', async ({ page, home }) => {
  home.simulator.changeSettings({ empty_off: true, quiet_mode: false }, home.now())
  await logIn(page)
  await goTo(page, 'Pengaturan')
  const primary = await tokenColor(page, 'primary')
  const quiet = page.getByRole('switch', { name: 'Mode senyap' })
  await expect(quiet).not.toBeChecked()
  expect((await drawnColors(quiet)).get(primary) ?? 0).toBe(0)
  const thumb = quiet.locator('[data-slot=switch-thumb]')
  const off = (await thumb.boundingBox())!.x
  await quiet.click()
  await expect(quiet).toBeChecked()
  await expect(quiet).not.toHaveAttribute('aria-disabled', 'true')
  await page.mouse.move(0, 0)
  await expect.poll(async () => (await thumb.boundingBox())!.x - off).toBe(20)
  expect((await drawnColors(quiet)).get(primary) ?? 0).toBeGreaterThan(0.4)
})

test('the theme stays after a refresh, and the other theme is never seen', async ({ page, home, colorScheme }) => {
  void home
  const other = colorScheme === 'dark' ? 'light' : 'dark'
  await logIn(page)
  await goTo(page, 'Pengaturan')
  const wrong = await tokenColor(page, 'background')
  await page.getByRole('radio', { name: other === 'dark' ? 'Gelap' : 'Terang' }).click()
  const right = await tokenColor(page, 'background')
  expect(right).not.toBe(wrong)

  // Writes down the background at every frame of the next load.
  await page.addInitScript(() => {
    const seen = new Set<string>()
    Object.assign(window, { seen })
    const look = () => {
      if (document.body) seen.add(getComputedStyle(document.body).backgroundColor)
      requestAnimationFrame(look)
    }
    look()
  })
  await page.reload()
  await expect(page.getByRole('heading', { level: 1, name: 'Pengaturan' })).toBeVisible()
  const seen = await page.evaluate(() => [...(window as unknown as { seen: Set<string> }).seen])
  expect(seen).toContain(right)
  expect(seen).not.toContain(wrong)

  // The color of the browser around the page follows too, and "system" is really the system.
  const barColor = () =>
    page.evaluate(() =>
      [...document.querySelectorAll<HTMLMetaElement>('meta[name=theme-color]')]
        .filter((tag) => matchMedia(tag.media).matches)
        .map((tag) => tag.dataset.scheme),
    )
  expect(await barColor()).toEqual([other])
  await page.getByRole('radio', { name: 'Ikuti perangkat' }).click()
  expect(await tokenColor(page, 'background')).toBe(wrong)
  expect(await barColor()).toEqual([colorScheme])
})

test('the theme buttons have an icon and the same size on a small phone', async ({ page, home }) => {
  void home
  await page.setViewportSize({ width: 320, height: 700 })
  await logIn(page)
  await goTo(page, 'Pengaturan')
  const choices = page.getByRole('region', { name: 'Tampilan' }).locator('[data-slot=choice]')
  await expect(choices).toHaveCount(3)
  const sizes = () =>
    choices.evaluateAll((nodes) =>
      nodes.map((node) => {
        const { width, height } = node.getBoundingClientRect()
        return `${width.toFixed(1)} x ${height.toFixed(1)}`
      }),
    )
  const [size] = await sizes()
  for (const choice of await choices.all()) {
    await expect(choice.locator('svg')).toBeVisible()
    // The chosen one is bold, and that may not make it bigger.
    await choice.click()
    await expect(choice).toBeChecked()
    expect(await sizes()).toEqual([size, size, size])
  }
  // "Ikuti perangkat" needs two lines, and the icons are still in one row.
  const tops = () =>
    page.locator('[data-slot=choice] svg').evaluateAll((icons) => icons.map((icon) => icon.getBoundingClientRect().top))
  expect(new Set(await tops()).size).toBe(1)
  // The same for "Same as device".
  await page.getByRole('radio', { name: 'English' }).click()
  await expect(page.getByRole('radio', { name: 'Same as device' })).toBeVisible()
  expect(new Set(await tops()).size).toBe(1)
})

test('the two languages have the same size on a small phone, each on one line', async ({ page, home }) => {
  void home
  await page.setViewportSize({ width: 320, height: 700 })
  await logIn(page)
  await goTo(page, 'Pengaturan')
  const choices = page.getByRole('region', { name: /^(Bahasa|Language)$/ }).locator('[data-slot=choice]')
  await expect(choices).toHaveText(['Bahasa Indonesia', 'English'])
  const sizes = () =>
    choices.evaluateAll((nodes) =>
      nodes.map((node) => {
        const { width, height } = node.getBoundingClientRect()
        return `${width.toFixed(1)} x ${height.toFixed(1)}`
      }),
    )
  const before = await sizes()
  expect(before[0]).toBe(before[1])
  for (const choice of [choices.nth(1), choices.nth(0)]) {
    await choice.click()
    await expect(choice).toBeChecked()
    expect(await sizes()).toEqual(before)
    const lines = await choice.locator('span').evaluate((node) => node.getClientRects().length)
    expect(lines).toBe(1)
  }
})

test('a locked control looks locked, also when it is on or under the pointer', async ({ page, home }) => {
  await logIn(page)
  await goTo(page, 'Pengaturan')
  const automatic = page.getByRole('switch', { name: 'Matikan AC otomatis' })
  const timeout = page.getByLabel('Matikan AC setelah kamar kosong selama')
  await expect(automatic).toBeChecked()
  const primary = await tokenColor(page, 'primary')
  const outline = await tokenColor(page, 'control')

  home.loseDevice()
  await expect(automatic).toHaveAttribute('aria-disabled', 'true')
  await expect(automatic).toBeChecked()
  await expect(automatic).toHaveCSS('border-top-style', 'dashed')
  expect((await drawnColors(automatic)).get(primary) ?? 0).toBe(0)

  // The browser also gives a control the hover look when the pointer is on its label.
  await page.getByText('Matikan AC setelah kamar kosong selama').hover()
  await expect(timeout).toHaveCSS('border-top-color', outline)
  await page.getByText('Matikan AC otomatis').hover()
  await expect(automatic).toHaveCSS('border-top-color', outline)
})
