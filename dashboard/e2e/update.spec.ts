import { DEV_UPDATE_PASSWORD } from '../tools/broker.ts'
import { expect, goTo, logIn, test } from './fixtures.ts'

test.use({ firmwareReleases: ['0.2.0', '0.3.0'] })

const WIDTHS = [320, 390, 768, 1280]

test('an update from the password to the new version', async ({ page, home, published }) => {
  home.setTicking(false)
  await logIn(page)
  await goTo(page, 'Pengaturan')
  const section = page.getByRole('region', { name: 'Update firmware' })
  const install = section.getByRole('button', { name: 'Pasang versi 0.3.0' })
  const password = section.getByLabel('Kata sandi update')

  await password.fill('wrong')
  await install.click()
  await expect(section.getByText('Update ditolak: kata sandi update salah.')).toBeVisible()
  await expect(password).toHaveValue('')
  for (const width of WIDTHS) {
    await page.setViewportSize({ width, height: 700 })
    const sideways = await page.evaluate(
      () => document.documentElement.scrollWidth - document.documentElement.clientWidth,
    )
    expect(sideways, `at ${width}`).toBe(0)
  }

  await password.fill(DEV_UPDATE_PASSWORD)
  await password.press('Enter')
  await expect(section.getByText('Mengunduh versi 0.3.0, 0%. Alat tetap bekerja.')).toBeVisible()
  await expect(install).toHaveCount(0)
  const seconds = (count: number) => {
    for (let i = 0; i < count; i++) home.skip(1000)
  }
  seconds(2)
  await expect(section.getByText('Mengunduh versi 0.3.0, 40%. Alat tetap bekerja.')).toBeVisible()
  seconds(4)
  await expect(section.getByText('Alat restart untuk memasang versi 0.3.0.')).toBeVisible()
  seconds(1)
  await expect(section.getByText(/^Versi 0\.3\.0 dicoba selama 5 menit\./)).toBeVisible()
  home.skip(5 * 60_000)
  await expect(section.getByText('Versi 0.3.0 terpasang.')).toBeVisible()
  await expect(section.getByText('Belum ada versi baru.')).toBeVisible()
  await expect(page.getByRole('region', { name: 'Info alat' }).getByText('0.3.0')).toBeVisible()
  // One press is one command.
  expect(published.filter(({ type }) => type === 'ota_start')).toHaveLength(2)
})

test('a version that crashes: the old one is back, and it says why', async ({ page, home }) => {
  home.setTicking(false)
  await logIn(page)
  await goTo(page, 'Pengaturan')
  const section = page.getByRole('region', { name: 'Update firmware' })
  home.simulator.failNextUpdate('crash')
  await section.getByLabel('Kata sandi update').fill(DEV_UPDATE_PASSWORD)
  await section.getByRole('button', { name: 'Pasang versi 0.3.0' }).click()
  await expect(section.getByText(/^Mengunduh/)).toBeVisible()
  for (let i = 0; i < 8; i++) home.skip(1000)
  await expect(section.getByText(/^Versi 0\.3\.0 tidak jadi dipasang: alat restart sendiri\./)).toBeVisible()
  await expect(page.getByRole('region', { name: 'Info alat' }).getByText('0.0.0-sim')).toBeVisible()
})

test.describe('firmware from before', () => {
  test.use({ oldFirmware: true })
  test('it is not offered an update that it would not understand', async ({ page, home }) => {
    void home
    await logIn(page)
    await goTo(page, 'Pengaturan')
    await expect(page.getByRole('region', { name: 'Info alat' })).toBeVisible()
    await expect(page.getByRole('region', { name: 'Update firmware' })).toHaveCount(0)
  })
})
