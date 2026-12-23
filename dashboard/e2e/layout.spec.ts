import { DEV_MEMBER, acPanel, expect, goTo, logIn, test } from './fixtures.ts'
import type { Page } from '@playwright/test'

const HEIGHT = 700

const overflow = (page: Page) =>
  page.evaluate(() => document.documentElement.scrollWidth - document.documentElement.clientWidth)

/** How far the lowest thing of the page is above the bar, when scrolled to the end. */
const roomAboveBar = (page: Page) =>
  page.evaluate(() => {
    document.documentElement.scrollTop = document.documentElement.scrollHeight
    const bar = [...document.querySelectorAll('nav')].find((nav) => getComputedStyle(nav).position === 'fixed')
    const top = bar && bar.offsetHeight > 0 ? bar.getBoundingClientRect().top : innerHeight
    return top - document.querySelector('main')!.getBoundingClientRect().bottom
  })

test('no sideways scrolling, and the bar covers nothing', async ({ page, home }) => {
  await page.goto('/')
  for (const width of [320, 390, 768, 1280]) {
    await page.setViewportSize({ width, height: HEIGHT })
    expect(await overflow(page), `login at ${width}`).toBe(0)
  }
  await logIn(page)
  await acPanel(page).getByRole('button', { name: 'Matikan AC' }).click()
  await expect(acPanel(page).getByRole('button', { name: /^Bisa dinyalakan/ })).toBeVisible()
  home.send(home.simulator.toggleSensorError(home.now()))

  for (const name of ['Kamar', 'Radar', 'Pengaturan'] as const) {
    await goTo(page, name)
    for (const width of [320, 390, 768, 1280]) {
      await page.setViewportSize({ width, height: HEIGHT })
      expect(await overflow(page), `${name} at ${width}`).toBe(0)
      expect(await roomAboveBar(page), `${name} at ${width}`).toBeGreaterThanOrEqual(0)
      await expect(page.getByRole('navigation', { name: 'Halaman' })).toHaveCount(1)
    }
  }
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
