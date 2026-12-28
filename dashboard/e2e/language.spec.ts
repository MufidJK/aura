import type { Page } from '@playwright/test'
import { indonesianWords, wordsOf } from '../src/text/every-word.ts'
import { DEV_MEMBER, acPanel, expect, logIn, overflow, roomAboveBar, test } from './fixtures.ts'

const WIDTHS = [320, 1280]
const INDONESIAN = indonesianWords()

/**
 * What a user reads and what a screen reader says on this page. A part with its own `lang="id"` is
 * meant to be Indonesian: the name of that language.
 */
const everythingSaid = (page: Page) =>
  page.evaluate(() => {
    const parts: string[] = [document.title]
    const walk = (node: Element) => {
      if (node !== document.documentElement && node.getAttribute('lang') === 'id') return
      for (const name of ['aria-label', 'title', 'placeholder', 'alt']) {
        const value = node.getAttribute(name)
        if (value) parts.push(value)
      }
      for (const child of node.childNodes) {
        if (child instanceof Element) walk(child)
        else if (child.nodeType === Node.TEXT_NODE && child.textContent) parts.push(child.textContent)
      }
    }
    walk(document.body)
    return parts.join(' ')
  })

async function expectEnglish(page: Page, where: string): Promise<void> {
  const left = [...new Set(wordsOf(await everythingSaid(page)))].filter((word) => INDONESIAN.has(word))
  expect(left, `Indonesian words on ${where}`).toEqual([])
}

async function expectFits(page: Page, where: string): Promise<void> {
  const size = page.viewportSize()!
  for (const width of WIDTHS) {
    await page.setViewportSize({ width, height: 700 })
    expect(await overflow(page), `${where} at ${width}`).toBe(0)
    expect(await roomAboveBar(page), `${where} at ${width}`).toBeGreaterThanOrEqual(0)
  }
  await page.setViewportSize(size)
}

const goToSettings = (page: Page) => page.getByRole('link', { name: 'Pengaturan' }).click()

test('every page in English, without an Indonesian word, and it fits', async ({ page, home }) => {
  await logIn(page)
  // An answer, an event and a sensor problem, so that their sentences are on the page too.
  await acPanel(page).getByRole('button', { name: 'Matikan AC' }).click()
  await expect(acPanel(page).getByRole('button', { name: /^Bisa dinyalakan/ })).toBeVisible()
  home.send(home.simulator.toggleSensorError(home.now()))
  await goToSettings(page)
  await page.getByRole('radio', { name: 'English' }).click()

  // The same page, still logged in.
  await expect(page).toHaveURL(/#pengaturan$/)
  await expect(page.getByRole('heading', { level: 1, name: 'Settings' })).toBeVisible()
  await expect(page.locator('html')).toHaveAttribute('lang', 'en')
  await expect(page.getByRole('navigation', { name: 'Pages' })).toHaveCount(1)
  await expectEnglish(page, 'Settings')
  await expectFits(page, 'Settings')

  await page.getByRole('link', { name: 'Room' }).click()
  await expect(page.getByRole('heading', { name: 'AC is off' })).toBeVisible()
  await expectEnglish(page, 'Room')
  await expectFits(page, 'Room')

  // The page Ask, before the team code and after an answer. The answer is made up by the test.
  await page.route('**/api/ask', (route) =>
    route.fulfill({
      json: { code: 'ok', text: 'It is warm now.', card: 'weather', weather: { temperatureC: 27, humidityPct: 80, precipitationMm: 0, condition: 'cloudy' } },
    }),
  )
  await page.getByRole('link', { name: 'Ask' }).click()
  await expect(page.getByLabel('Team code')).toBeVisible()
  await expectEnglish(page, 'Ask, first use')
  await expectFits(page, 'Ask, first use')
  await page.getByLabel('Team code').fill('a-made-up-code-for-this-test')
  await page.getByRole('button', { name: 'Save code' }).click()
  // Of the two lists of examples, one is hidden and has no role.
  await page.getByRole('button', { name: 'How is the room right now?' }).click()
  await expectEnglish(page, 'Ask, empty')
  await page.getByRole('button', { name: 'Send' }).click()
  await expect(page.getByRole('list', { name: 'Conversation' })).toContainText('It is warm now.')
  if (page.viewportSize()!.width < 900) await page.getByRole('button', { name: /^Data in use/ }).click()
  await expectEnglish(page, 'Ask, answered')
  await expectFits(page, 'Ask, answered')

  await page.getByRole('link', { name: 'Radar' }).click()
  await expect(page.getByText('Updates every second')).toBeVisible()
  await expectEnglish(page, 'Radar')
  await expectFits(page, 'Radar')
  await page.getByRole('button', { name: 'Pause' }).click()
  await expect(page.getByText(/^Paused at \d\d:\d\d:\d\d$/)).toBeVisible()
  await expectEnglish(page, 'Radar, paused')

  await page.reload()
  await expect(page.getByRole('heading', { level: 1, name: 'Radar' })).toBeVisible()
  await expect(page.locator('html')).toHaveAttribute('lang', 'en')

  await page.getByRole('link', { name: 'Settings' }).click()
  await page.getByRole('button', { name: 'Log out' }).click()
  await expect(page.getByRole('button', { name: 'Log in' })).toBeVisible()
  await expectEnglish(page, 'login')
  for (const width of WIDTHS) {
    await page.setViewportSize({ width, height: 700 })
    expect(await overflow(page), `login at ${width}`).toBe(0)
  }

  // A wrong password, so that the error is read too.
  await page.getByLabel('Email').fill(DEV_MEMBER.username)
  await page.getByLabel('AURA password').fill('not-the-password')
  await page.getByRole('button', { name: 'Log in' }).click()
  await expect(page.getByText(/^Wrong email or password/)).toBeVisible()
  await expectEnglish(page, 'login with an error')
})

test('back to Indonesian', async ({ page, home }) => {
  home.setTicking(false)
  await logIn(page)
  await goToSettings(page)
  await page.getByRole('radio', { name: 'English' }).click()
  await page.getByRole('radio', { name: 'Bahasa Indonesia' }).click()
  await expect(page.getByRole('heading', { level: 1, name: 'Pengaturan' })).toBeVisible()
  await expect(page.locator('html')).toHaveAttribute('lang', 'id')
})
