import { expect, logIn, test } from './fixtures.ts'

test('the cooling forecast: learning, too early, and a number that fits at every width', async ({ page, home }) => {
  // Without this the temperature drifts a little by chance, and the forecast with it.
  home.simulator.setRandom(() => 0.5)
  await logIn(page)
  const readings = page.getByRole('region', { name: 'Suhu kamar' })
  const play = (sessions: number, minutesOn: number) =>
    home.send([...home.simulator.setCooling(sessions, minutesOn, home.now()), home.simulator.telemetry(home.now())])

  play(1, 20)
  await expect(readings).toContainText('AURA masih belajar kamar ini, baru 1 dari 3 sesi AC.')
  play(3, 5)
  await expect(readings).toContainText('Muncul 10 menit setelah AC menyala.')
  play(3, 20)
  await expect(readings).toContainText('Perkiraan 30 menit lagiSekitar 25,2 °CKisaran 24,6 sampai 25,8 °C')

  for (const width of [320, 390, 768, 1280]) {
    await page.setViewportSize({ width, height: 700 })
    const sideways = await page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth)
    expect(sideways, `at ${width}`).toBe(0)
  }

  // The device ends the session: the forecast goes, and the AC button is still there.
  await page.getByRole('button', { name: 'Matikan AC' }).click()
  await expect(readings).not.toContainText('Perkiraan')
  await expect(page.getByRole('button', { name: /^Bisa dinyalakan/ })).toBeVisible()
})
