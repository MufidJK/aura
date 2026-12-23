import { ANSWER_MS } from '../src/device/control.ts'
import { acPanel, expect, goTo, logIn, test } from './fixtures.ts'

test('AC off, the countdown, and on again after the rest', async ({ page, home }) => {
  await logIn(page)
  const panel = acPanel(page)
  await expect(panel.getByRole('button')).toHaveText(['Nyalakan AC', 'Matikan AC'])

  await panel.getByRole('button', { name: 'Matikan AC' }).click()
  await expect(panel.getByRole('heading', { name: 'AC mati' })).toBeVisible()
  await expect(panel.getByText('Perintah sudah dikirim ke AC.')).toBeVisible()

  const button = panel.getByRole('button')
  await expect(button).toHaveText(/^Bisa dinyalakan 2:5\d lagi$/)
  await expect(button).toHaveAttribute('aria-disabled', 'true')
  await expect(button).toHaveCSS('border-top-style', 'dashed')
  // Where it is, with force: Playwright does not click a locked button by itself.
  await button.click({ force: true })
  await expect(panel.getByRole('heading', { name: 'AC mati' })).toBeVisible()

  home.finishRest()
  await expect(button).toHaveText('Nyalakan AC')
  expect((await button.boundingBox())?.height).toBe(52)
  await button.click()
  await expect(panel.getByRole('heading', { name: 'AC menyala' })).toBeVisible()
  await expect(button).toHaveText('Matikan AC')

  const events = page.getByRole('region', { name: 'Kejadian terakhir' }).getByRole('listitem')
  await expect(events).toHaveText([/AC dinyalakan lewat aplikasi$/, /AC dimatikan lewat aplikasi$/])
})

test('refused by the device', async ({ page, home }) => {
  home.simulator.toggleCodes()
  await logIn(page)
  const panel = acPanel(page)
  await panel.getByRole('button', { name: 'Nyalakan AC' }).click()
  await expect(
    panel.getByText('AC belum dinyalakan: kode remote AC belum direkam di alat. Rekam kode remote di alat dulu.'),
  ).toBeVisible()
  await expect(panel.getByRole('button', { name: 'Nyalakan AC' })).not.toHaveAttribute('aria-disabled', 'true')

  // Somebody turns it on with the button on the device: the refusal is old news.
  home.simulator.toggleCodes()
  home.send(home.simulator.pressAcButton('on', home.now()).messages)
  await expect(panel.getByRole('heading', { name: 'AC menyala' })).toBeVisible()
  await expect(panel.getByText(/^AC belum dinyalakan/)).toHaveCount(0)
})

test('a slow double tap is one command', async ({ page, home }) => {
  await logIn(page)
  const panel = acPanel(page)
  await panel.getByRole('button', { name: 'Nyalakan AC' }).click()
  await expect(panel.getByRole('heading', { name: 'AC menyala' })).toBeVisible()
  // The button is now "Matikan AC". With the mouse, because click() would wait until it is free.
  const { x, y } = (await panel.getByRole('button', { name: 'Matikan AC' }).boundingBox())!
  await page.mouse.click(x + 20, y + 20)
  await expect(panel.getByRole('button', { name: 'Matikan AC' })).not.toHaveAttribute('aria-disabled', 'true', {
    timeout: 5000,
  })
  await expect(panel.getByRole('heading', { name: 'AC menyala' })).toBeVisible()
  expect(home.simulator.state(home.now()).body).toMatchObject({ ac: { power: 'on' } })
  // A refused second command would be a second line here.
  await expect(page.getByRole('region', { name: 'Kejadian terakhir' }).getByRole('listitem')).toHaveCount(1)
})

test('no answer from the device', async ({ page, home }) => {
  await logIn(page)
  home.simulator.toggleSilent()
  const panel = acPanel(page)
  await panel.getByRole('button', { name: 'Matikan AC' }).click()
  const sending = panel.getByRole('button', { name: 'Mengirim' })
  await expect(sending).toHaveAttribute('aria-disabled', 'true')
  await expect(panel.getByRole('button', { name: 'Nyalakan AC' })).toHaveAttribute('aria-disabled', 'true')
  await expect(panel.getByText(/^Alat belum menjawab\. Perintah mungkin tetap sampai/)).toBeVisible({
    timeout: ANSWER_MS + 3000,
  })
  await expect(panel.getByRole('button')).toHaveText(['Nyalakan AC', 'Matikan AC'])
})

test('the connection is lost while a command waits', async ({ page, home }) => {
  await logIn(page)
  home.simulator.toggleSilent()
  const panel = acPanel(page)
  await panel.getByRole('button', { name: 'Matikan AC' }).click()
  await expect(panel.getByRole('button', { name: 'Mengirim' })).toBeVisible()

  home.broker.dropConnections()
  await expect(panel.getByText(/^Alat belum menjawab\. Perintah mungkin tetap sampai/)).toBeVisible()
  home.simulator.toggleSilent()
  await expect(page.getByText('Online', { exact: true })).toBeVisible({ timeout: 15_000 })
  // The device answers again, and nothing of the old command comes.
  await expect(panel.getByRole('button', { name: 'Matikan AC' })).not.toHaveAttribute('aria-disabled', 'true')
  await expect(panel.getByRole('heading', { name: 'Status AC belum diketahui' })).toBeVisible()
})

test('the device goes offline', async ({ page, home }) => {
  await logIn(page)
  home.loseDevice()
  await expect(page.getByText('Alat offline. Cek listrik dan WiFi alat.')).toBeVisible()
  for (const button of await acPanel(page).getByRole('button').all()) {
    await expect(button).toHaveAttribute('aria-disabled', 'true')
  }
  await goTo(page, 'Pengaturan')
  await expect(page.getByText('Alat offline. Cek listrik dan WiFi alat.')).toBeVisible()
  await expect(page.getByText('Setelan bisa diubah kalau alat online.')).toBeVisible()
})
