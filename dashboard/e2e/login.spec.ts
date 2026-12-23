import { DEV_MEMBER, drawnColors, expect, logIn, test, tokenColor } from './fixtures.ts'

test('the browser accepts the manifest, so the page can be installed', async ({ page, context }) => {
  await page.goto('/')
  const browser = await context.newCDPSession(page)
  const { url, errors } = await browser.send('Page.getAppManifest')
  expect(new URL(url).pathname).toBe('/manifest.webmanifest')
  expect(errors).toEqual([])
  const { installabilityErrors } = await browser.send('Page.getInstallabilityErrors')
  // The tests run in a private window, where no page can be installed.
  expect(installabilityErrors.map((error) => error.errorId).filter((id) => id !== 'in-incognito')).toEqual([])
})

test('the checkbox "Ingat perangkat ini" looks checked after a click', async ({ page }) => {
  await page.goto('/')
  const box = page.getByRole('checkbox', { name: 'Ingat perangkat ini' })
  const primary = await tokenColor(page, 'primary')
  const mark = await tokenColor(page, 'on-primary')

  const before = await drawnColors(box)
  expect(before.get(primary) ?? 0).toBe(0)
  expect(before.get(mark) ?? 0).toBe(0)

  await page.getByText('Ingat perangkat ini').click()
  await page.mouse.move(0, 0)
  await expect(box).toBeChecked()
  const after = await drawnColors(box)
  // Filled with the main color, and a check mark on it. The mark is thin: most of it is blended.
  expect(after.get(primary) ?? 0).toBeGreaterThan(0.4)
  expect(after.get(mark) ?? 0).toBeGreaterThan(0.01)
})

test('a remembered login is still there after a refresh, and log out forgets it', async ({ page, home }) => {
  void home
  await page.goto('/')
  await page.getByText('Ingat perangkat ini').click()
  await page.getByLabel('Email').fill(DEV_MEMBER.username)
  await page.getByLabel('Kata sandi AURA').fill(DEV_MEMBER.password)
  await page.getByRole('button', { name: 'Masuk' }).click()
  await expect(page.getByText('Online', { exact: true })).toBeVisible()

  await page.goto('/#pengaturan')
  await page.reload()
  await expect(page.getByRole('heading', { level: 1, name: 'Pengaturan' })).toBeFocused()
  await expect(page.getByText(DEV_MEMBER.username)).toBeVisible()
  await page.getByRole('button', { name: 'Keluar' }).click()
  await expect(page.getByRole('button', { name: 'Masuk' })).toBeVisible()
  expect(await page.evaluate(() => localStorage.length + sessionStorage.length)).toBe(0)
})

test('log out in one tab logs out the other tab', async ({ page, home, context }) => {
  void home
  await logIn(page)
  const other = await context.newPage()
  await logIn(other)
  await other.goto('/#pengaturan')
  await other.getByRole('button', { name: 'Keluar' }).click()
  await expect(page.getByRole('button', { name: 'Masuk' })).toBeVisible()
})
