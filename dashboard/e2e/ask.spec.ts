// The page Tanya in a browser. /api/ask is answered by the test: the server has tests of its own.

import type { Page } from '@playwright/test'
import type { AskAnswer, AskRequest, Weather } from '../src/ask/contract.ts'
import { acPanel, expect, goTo, logIn, overflow, roomAboveBar, test, type Home } from './fixtures.ts'

const CODE = 'kode-uji-yang-cukup-panjang-1234'
const WEATHER: Weather = { temperatureC: 27, humidityPct: 80, precipitationMm: 0, condition: 'cloudy' }

type Reply = AskAnswer | 'abort'
const STATUS: Partial<Record<AskAnswer['code'], number>> = { code: 401, limit: 429, day_limit: 429, off: 503, failed: 502, invalid: 400 }

/** The server: it gives the replies in turn, and then the last one again. */
async function server(page: Page, ...replies: Reply[]) {
  const asked: { body: AskRequest; code: string }[] = []
  await page.route('**/api/ask', async (route) => {
    asked.push({ body: route.request().postDataJSON() as AskRequest, code: route.request().headers()['x-aura-code']! })
    const reply = replies[Math.min(asked.length, replies.length) - 1] ?? { code: 'ok', text: 'Baik.', card: 'none' }
    if (reply === 'abort') return route.abort()
    await route.fulfill({ status: STATUS[reply.code] ?? 200, json: reply })
  })
  return asked
}

/** The browser reports an answer of 401 or 429 by itself. Those are the point of some tests. */
const allowFailedRequests = (problems: string[]) =>
  problems.splice(0, problems.length, ...problems.filter((problem) => !problem.startsWith('Failed to load resource')))

const isPhone = (page: Page) => page.viewportSize()!.width < 900
const input = (page: Page) => page.getByRole('textbox', { name: 'Pertanyaan' })
const send = (page: Page) => page.getByRole('button', { name: 'Kirim' })
const chat = (page: Page) => page.getByRole('list', { name: 'Percakapan' })
const liveRegion = (page: Page) => page.getByRole('status')
/** Of the two lists of examples, one is hidden. */
const example = (page: Page, name: string) => page.getByRole('button', { name })

/** Logged in, with one reading of the device, which would otherwise come after some seconds. */
async function open(page: Page, home: Home) {
  await logIn(page)
  home.send([home.simulator.telemetry(home.now())])
  await goTo(page, 'Tanya')
  await expect(page.getByRole('heading', { level: 1, name: 'Tanya' })).toBeVisible()
}

async function openWithCode(page: Page, home: Home) {
  await open(page, home)
  await page.getByLabel('Kode tim').fill(CODE)
  await page.getByRole('button', { name: 'Simpan kode' }).click()
  await expect(input(page)).toBeVisible()
}

async function ask(page: Page, question: string) {
  await input(page).fill(question)
  await input(page).press('Enter')
}

test('first use: where the questions go, and the team code', async ({ page, home }) => {
  home.setTicking(false)
  const asked = await server(page)
  await open(page, home)
  await expect(page.getByText('dikirim ke Google atau Groq')).toBeVisible()
  await expect(page.getByText('Jangan tulis data pribadi.')).toBeVisible()
  await expect(input(page)).toHaveCount(0)

  await page.getByRole('button', { name: 'Simpan kode' }).click()
  await expect(page.getByText('Isi kode tim dulu.')).toBeVisible()
  await expect(page.getByLabel('Kode tim')).toBeFocused()

  await page.getByLabel('Kode tim').fill(CODE)
  await page.getByLabel('Kode tim').press('Enter')
  await expect(input(page)).toBeVisible()
  await expect(page.getByText('Dijawab Gemini atau Groq, bisa salah. Jangan tulis data pribadi.')).toBeVisible()
  await expect(send(page)).toHaveAttribute('aria-disabled', 'true')
  expect(asked).toHaveLength(0)

  // Where the login is: without "Ingat perangkat ini", only in the tab.
  expect(await page.evaluate(() => [sessionStorage.getItem('aura.team-code'), localStorage.getItem('aura.team-code')])).toEqual([CODE, null])
  await page.reload()
  await expect(input(page)).toBeVisible()
})

test('a question and its answer, and it is read once', async ({ page, home }) => {
  let answer = () => {}
  const waiting = new Promise<void>((resolve) => (answer = resolve))
  const asked = await server(page, { code: 'ok', text: 'Sekarang hangat.', card: 'room' })
  await page.route('**/api/ask', async (route) => {
    await waiting
    await route.fallback()
  })
  await openWithCode(page, home)

  await ask(page, 'kamar gw gimana?')
  await expect(chat(page)).toContainText('kamar gw gimana?')
  await expect(chat(page)).toContainText('Mencari jawaban')
  await expect(liveRegion(page)).toContainText('Mencari jawaban')
  // No second question while one is on its way.
  await input(page).fill('lagi')
  await expect(send(page)).toHaveAttribute('aria-disabled', 'true')
  await input(page).press('Enter')

  answer()
  await expect(chat(page)).toContainText('Sekarang hangat.')
  await expect(chat(page)).not.toContainText('Mencari jawaban')
  await expect(liveRegion(page)).toContainText('Sekarang hangat.')
  await expect(chat(page).locator('[data-card=room]')).toContainText('°C')
  await expect(input(page)).toHaveValue('lagi')

  expect(asked).toHaveLength(1)
  expect(asked[0]!.code).toBe(CODE)
  expect(asked[0]!.body).toMatchObject({ question: 'kamar gw gimana?', language: 'id', room: { data: 'live' } })
  expect(JSON.stringify(asked[0]!.body)).not.toMatch(/presence|occupied|distance|_cm|lux|aura-01|@/)

  // The list itself is not a live region, so old answers are not read again.
  await expect(chat(page)).not.toHaveAttribute('aria-live')
  await goTo(page, 'Kamar')
  await goTo(page, 'Tanya')
  await expect(chat(page)).toContainText('Sekarang hangat.')
  await expect(liveRegion(page).getByText('Sekarang hangat.')).toHaveCount(1)
})

test('an example question is put in the input, and only sent with the button', async ({ page, home }) => {
  home.setTicking(false)
  const asked = await server(page)
  await openWithCode(page, home)
  await input(page).fill('sesuatu')
  await example(page, '30 menit lagi seadem apa?').click()
  await expect(input(page)).toHaveValue('30 menit lagi seadem apa?')
  await expect(input(page)).toBeFocused()
  expect(await input(page).evaluate((field: HTMLInputElement) => field.selectionStart)).toBe(25)
  await expect(send(page)).not.toHaveAttribute('aria-disabled')
  expect(asked).toHaveLength(0)

  await send(page).click()
  await expect(chat(page)).toContainText('Baik.')
  expect(asked.map(({ body }) => body.question)).toEqual(['30 menit lagi seadem apa?'])
  // On a phone they go away. On a laptop they stay in the right column.
  await expect(example(page, 'Di luar panas gak?')).toHaveCount(isPhone(page) ? 0 : 1)
})

test('"Data yang dipakai": a row that opens on a phone, a column on a laptop', async ({ page, home }) => {
  await server(page, { code: 'ok', text: 'Berawan.', card: 'weather', weather: WEATHER })
  await openWithCode(page, home)
  const row = page.getByRole('button', { name: /^Data yang dipakai/ })
  const humidity = page.getByText('Kelembapan', { exact: true }).locator('visible=true')

  if (isPhone(page)) {
    await expect(row).toHaveAttribute('aria-expanded', 'false')
    await expect(row).toContainText(/°C, (AC menyala|AC mati|Status AC belum diketahui)/)
    expect((await row.boundingBox())!.height).toBeGreaterThanOrEqual(48)
    await expect(humidity).toHaveCount(0)
    await row.click()
    await expect(row).toHaveAttribute('aria-expanded', 'true')
    await expect(humidity).toHaveCount(1)
  } else {
    await expect(row).toBeHidden()
    await expect(page.getByRole('complementary', { name: 'Data yang dipakai' })).toContainText('Kelembapan')
  }

  await expect(page.getByText('Di luar', { exact: true }).locator('visible=true')).toHaveCount(0)
  await ask(page, 'cuaca?')
  await expect(page.getByText('Di luar', { exact: true }).locator('visible=true').first()).toBeVisible()
  const source = page.getByRole('link', { name: 'Cuaca dari Open-Meteo' }).locator('visible=true').first()
  await expect(source).toHaveAttribute('href', 'https://open-meteo.com/')
  if (isPhone(page)) {
    await row.click()
    await expect(row).toHaveAttribute('aria-expanded', 'false')
    await expect(humidity).toHaveCount(0)
  }
})

test('every card is filled by the app, and none can switch the AC', async ({ page, home }) => {
  home.setTicking(false)
  const cards = ['room', 'ac', 'forecast', 'presence', 'weather'] as const
  await server(
    page,
    ...cards.map((card) => ({ code: 'ok', text: `Kartu ${card}.`, card, ...(card === 'weather' && { weather: WEATHER }) }) as const),
    { code: 'ok', text: 'Tanpa kartu.', card: 'none' },
  )
  await openWithCode(page, home)
  for (const card of cards) {
    await ask(page, card)
    await expect(chat(page).locator(`[data-card=${card}]`)).toBeVisible()
  }
  await ask(page, 'none')
  await expect(chat(page)).toContainText('Tanpa kartu.')
  await expect(chat(page).locator('[data-card]')).toHaveCount(5)
  await expect(chat(page).getByRole('button')).toHaveCount(0)
  await expect(chat(page).locator('[data-card=weather]')).toContainText('27 °C, berawan')
  await expect(chat(page).getByRole('link', { name: 'Cuaca dari Open-Meteo' })).toHaveCount(1)

  // The same words as the page Kamar.
  const presence = await chat(page).locator('[data-card=presence] p').first().textContent()
  await goTo(page, 'Kamar')
  await expect(page.getByRole('heading', { name: presence!, exact: true })).toBeVisible()
})

test('every error keeps the question, and every guard has its sentence', async ({ page, home, problems }) => {
  home.setTicking(false)
  const errors = [
    ['limit', 'Lagi ramai, coba lagi sebentar.'],
    ['day_limit', 'Jatah tanya hari ini habis, coba lagi besok.'],
    ['off', 'Tanya belum aktif di server.'],
    ['failed', 'Belum bisa menjawab.'],
    ['invalid', 'Pertanyaan tidak terkirim.'],
  ] as const
  const guards = [
    ['number_guard', 'Angka di jawaban tidak cocok dengan data'],
    ['action_guard', 'Pakai tombol di halaman Kamar.'],
    ['leak_guard', 'Pertanyaan itu tidak bisa dijawab.'],
  ] as const
  await server(page, ...errors.map(([code]) => ({ code })), 'abort', ...guards.map(([code]) => ({ code })))
  await openWithCode(page, home)
  const notice = page.locator('[data-slot=ask-notice]')

  for (const [, sentence] of errors) {
    await input(page).fill('suhu?')
    await input(page).press('Enter')
    await expect(notice).toContainText(sentence)
    await expect(input(page)).toHaveValue('suhu?')
    await expect(liveRegion(page)).toContainText(sentence)
    await expect(chat(page)).toHaveCount(0)
    await input(page).fill('')
  }
  await ask(page, 'tanpa jaringan')
  await expect(notice).toContainText('Belum bisa menjawab.')
  await expect(input(page)).toHaveValue('tanpa jaringan')

  for (const [, sentence] of guards) {
    await ask(page, 'suhu?')
    await expect(chat(page).getByRole('listitem').last()).toContainText(sentence)
    await expect(notice).toHaveCount(0)
  }
  await expect(chat(page).locator('[data-card]')).toHaveCount(1)
  allowFailedRequests(problems)
})

test('a wrong code is removed and asked for again', async ({ page, home, problems }) => {
  home.setTicking(false)
  const asked = await server(page, { code: 'code' }, { code: 'ok', text: 'Baik.', card: 'none' })
  await openWithCode(page, home)
  await ask(page, 'suhu?')
  await expect(page.getByText('Kode tim salah. Masukkan lagi.').first()).toBeVisible()
  await expect(page.getByLabel('Kode tim')).toHaveAttribute('aria-invalid', 'true')
  expect(await page.evaluate(() => sessionStorage.getItem('aura.team-code'))).toBeNull()

  await page.getByLabel('Kode tim').fill(`${CODE}-baru`)
  await page.getByRole('button', { name: 'Simpan kode' }).click()
  await expect(input(page)).toHaveValue('suhu?')
  await send(page).click()
  await expect(chat(page)).toContainText('Baik.')
  expect(asked[1]!.code).toBe(`${CODE}-baru`)
  allowFailedRequests(problems)
})

test('an answer with HTML and a link is plain text', async ({ page, home }) => {
  home.setTicking(false)
  const nasty = '<img src=x onerror=alert(1)> [klik](https://contoh.example) **tebal** <a href="https://contoh.example">sini</a>'
  await server(page, { code: 'ok', text: nasty, card: 'none' })
  let dialogs = 0
  page.on('dialog', async (dialog) => {
    dialogs += 1
    await dialog.dismiss()
  })
  await openWithCode(page, home)
  await ask(page, 'x')
  await expect(chat(page)).toContainText(nasty)
  await expect(chat(page).locator('a, img, b, strong')).toHaveCount(0)
  expect(await overflow(page)).toBe(0)
  expect(dialogs).toBe(0)
})

test('the chat survives the pages and the language, and ends with a logout with the code', async ({ page, home }) => {
  home.setTicking(false)
  const asked = await server(page, { code: 'ok', text: 'Jawaban pertama.', card: 'ac' }, { code: 'ok', text: 'Second answer.', card: 'none' })
  await openWithCode(page, home)
  await ask(page, 'ac?')
  const card = await chat(page).locator('[data-card=ac]').textContent()

  await goTo(page, 'Pengaturan')
  await page.getByRole('radio', { name: 'English' }).click()
  await page.getByRole('link', { name: 'Ask' }).click()
  const english = page.getByRole('list', { name: 'Conversation' })
  // Old messages and their cards are not translated.
  await expect(english).toContainText('Jawaban pertama.')
  await expect(english.locator('[data-card=ac]')).toHaveText(card!)
  await page.getByRole('textbox', { name: 'Question' }).fill('and now?')
  await page.getByRole('button', { name: 'Send' }).click()
  await expect(english).toContainText('Second answer.')
  expect(asked[1]!.body.language).toBe('en')
  expect(asked[1]!.body.history).toEqual([
    { role: 'user', text: 'ac?' },
    { role: 'assistant', text: 'Jawaban pertama.' },
  ])

  await page.getByRole('link', { name: 'Settings' }).click()
  await page.getByRole('radio', { name: 'Bahasa Indonesia' }).click()
  await page.getByRole('button', { name: 'Keluar' }).click()
  await expect(page.getByRole('button', { name: 'Masuk' })).toBeVisible()
  expect(await page.evaluate(() => [sessionStorage.getItem('aura.team-code'), localStorage.getItem('aura.team-code')])).toEqual([null, null])

  await logIn(page)
  await goTo(page, 'Tanya')
  await expect(page.getByLabel('Kode tim')).toBeVisible()
  await expect(page.getByText('Jawaban pertama.')).toHaveCount(0)
})

test('with the keyboard only', async ({ page, home }) => {
  home.setTicking(false)
  const asked = await server(page)
  await logIn(page)
  const link = page.getByRole('link', { name: 'Tanya' })
  await link.focus()
  await page.keyboard.press('Enter')
  await expect(page.getByRole('heading', { level: 1, name: 'Tanya' })).toBeFocused()

  await page.keyboard.press('Tab')
  await expect(page.getByLabel('Kode tim')).toBeFocused()
  await page.keyboard.type(CODE)
  await page.keyboard.press('Enter')
  await expect(input(page)).toBeVisible()

  if (isPhone(page)) {
    // The row, then the three examples.
    const row = page.getByRole('button', { name: /^Data yang dipakai/ })
    await row.focus()
    await page.keyboard.press('Enter')
    await expect(row).toHaveAttribute('aria-expanded', 'true')
    await page.keyboard.press('Space')
    await expect(row).toHaveAttribute('aria-expanded', 'false')
    await page.keyboard.press('Tab')
    await expect(example(page, 'Kamar sekarang gimana?')).toBeFocused()
  } else {
    await input(page).focus()
    await page.keyboard.press('Shift+Tab')
    for (let n = 0; n < 8 && !(await example(page, 'Kamar sekarang gimana?').evaluate((button) => button === document.activeElement)); n += 1) {
      await page.keyboard.press('Tab')
    }
    await expect(example(page, 'Kamar sekarang gimana?')).toBeFocused()
  }
  await page.keyboard.press('Enter')
  await expect(input(page)).toBeFocused()
  await expect(input(page)).toHaveValue('Kamar sekarang gimana?')
  expect(asked).toHaveLength(0)
  await page.keyboard.press('Enter')
  await expect(chat(page)).toContainText('Baik.')
})

test('it fits from 320 px to a laptop, with the input above the bar', async ({ page, home }) => {
  home.setTicking(false)
  await server(page, { code: 'ok', text: `Jawaban yang panjang sekali ${'dan panjang '.repeat(20)}`, card: 'weather', weather: WEATHER })
  await open(page, home)
  const sizes = [
    { width: 320, height: 640 },
    { width: 390, height: 844 },
    { width: 900, height: 700 },
    { width: 1280, height: 800 },
  ]
  const expectFits = async (what: string) => {
    for (const size of sizes) {
      await page.setViewportSize(size)
      expect(await overflow(page), `${what} at ${size.width}`).toBe(0)
      expect(await roomAboveBar(page), `${what} at ${size.width}`).toBeGreaterThanOrEqual(0)
      // Four words of the bar, each on one line.
      for (const link of await page.getByRole('navigation', { name: 'Halaman' }).getByRole('link').all()) {
        expect((await link.boundingBox())!.height, `${what} at ${size.width}`).toBeLessThanOrEqual(64)
        expect(await link.evaluate((a) => a.scrollWidth <= a.clientWidth), `${what} at ${size.width}`).toBe(true)
      }
    }
  }
  await expectFits('first use')
  await page.getByLabel('Kode tim').fill(CODE)
  await page.getByRole('button', { name: 'Simpan kode' }).click()
  await expectFits('empty chat')
  for (let n = 0; n < 4; n += 1) {
    await ask(page, `pertanyaan ${n} ${'x'.repeat(200)}`)
    await expect(chat(page).locator('[data-card]')).toHaveCount(n + 1)
  }
  await expectFits('long chat')

  // In a short window, also one that a keyboard has made shorter, the input stays in view.
  for (const size of [{ width: 320, height: 420 }, { width: 1280, height: 500 }]) {
    await page.setViewportSize(size)
    for (const scroll of [0, 100_000]) {
      await page.evaluate((top) => (document.documentElement.scrollTop = top), scroll)
      const field = (await input(page).boundingBox())!
      const bar = size.width < 900 ? (await page.getByRole('navigation', { name: 'Halaman' }).boundingBox())!.y : size.height
      expect(field.y + field.height, `${size.width}x${size.height} at ${scroll}`).toBeLessThanOrEqual(bar)
      expect(field.y, `${size.width}x${size.height} at ${scroll}`).toBeGreaterThanOrEqual(0)
    }
    const button = (await send(page).boundingBox())!
    expect(Math.min(button.width, button.height)).toBeGreaterThanOrEqual(44)
    if (size.width >= 900) {
      // The chat scrolls, the right column stays.
      const side = (await page.getByRole('complementary', { name: 'Data yang dipakai' }).boundingBox())!
      const widest = (await example(page, 'Di luar panas gak?').boundingBox())!
      expect(widest.width).toBe(320)
      expect(side.y).toBeGreaterThanOrEqual(0)
      expect(side.y).toBeLessThan(120)
    }
  }
})

// Chromium has no keyboard. The window gets lower and keeps its width, which is what the keyboard of
// a phone does with `interactive-widget=resizes-content`.
test.describe('with the keyboard of a phone', () => {
  test.skip(({ viewport }) => viewport!.width >= 900, 'only a phone has a keyboard that takes room')

  const FULL = 844
  const WITH_KEYBOARD = 500
  const setHeight = (page: Page, height: number) => page.setViewportSize({ width: page.viewportSize()!.width, height })
  /** Hidden, it has no role. The one of the header is hidden on a phone. */
  const bar = (page: Page) => page.getByRole('navigation', { name: 'Halaman' })
  const scrollTop = (page: Page) => page.evaluate(() => Math.round(document.documentElement.scrollTop))
  /** A resize and a scroll are reported with the next frame. */
  const nextFrames = (page: Page) =>
    page.evaluate(() => new Promise<void>((resolve) => requestAnimationFrame(() => requestAnimationFrame(() => resolve()))))

  /** Nine answers, and the focus in the question. */
  async function longChat(page: Page, home: Home) {
    home.setTicking(false)
    await server(page, ...Array.from({ length: 9 }, (_, n) => ({ code: 'ok', text: `Jawaban nomor ${n + 1}.`, card: 'none' }) as const))
    await openWithCode(page, home)
    for (let n = 1; n <= 9; n += 1) {
      await ask(page, `pertanyaan ${n}`)
      await expect(chat(page)).toContainText(`Jawaban nomor ${n}.`)
    }
    await expect(input(page)).toBeFocused()
  }

  test('the bar goes away, and comes back with the full height', async ({ page, home }) => {
    home.setTicking(false)
    await server(page)
    await openWithCode(page, home)
    await input(page).tap()
    await setHeight(page, WITH_KEYBOARD)
    await expect(bar(page)).toHaveCount(0)
    const field = (await input(page).boundingBox())!
    expect(field.y).toBeGreaterThanOrEqual(0)
    expect(field.y + field.height).toBeLessThanOrEqual(WITH_KEYBOARD)

    // The back button of Android closes the keyboard, and the focus stays.
    await setHeight(page, FULL)
    await expect(bar(page)).toBeVisible()
    await expect(input(page)).toBeFocused()
  })

  test('a tap on "Kirim" sends while the keyboard is open', async ({ page, home }) => {
    home.setTicking(false)
    const asked = await server(page)
    await openWithCode(page, home)
    await setHeight(page, WITH_KEYBOARD)
    for (let n = 1; n <= 3; n += 1) {
      await input(page).tap()
      await input(page).fill(`pertanyaan ${n}`)
      await expect(bar(page)).toHaveCount(0)
      // A finger, not a click of the test: it moves the focus to the button before the button is pressed.
      await send(page).tap()
      await expect.poll(() => asked.length).toBe(n)
      await expect(chat(page).getByText('Baik.')).toHaveCount(n)
    }
  })

  test('the newest answer stays above the input', async ({ page, home }) => {
    await longChat(page, home)
    const newest = chat(page).getByText('Jawaban nomor 9.')
    /** Its lower edge is on top there: not under the input, and not outside the window. */
    const inView = () =>
      newest.evaluate((answer) => {
        const { left, bottom } = answer.getBoundingClientRect()
        return answer.contains(document.elementFromPoint(left + 4, bottom - 2))
      })
    await expect.poll(inView).toBe(true)
    for (const height of [WITH_KEYBOARD, FULL, WITH_KEYBOARD]) {
      await setHeight(page, height)
      await nextFrames(page)
      await expect.poll(inView, `at ${height}`).toBe(true)
      const [answer, field] = [(await newest.boundingBox())!, (await input(page).boundingBox())!]
      expect(answer.y + answer.height, `at ${height}`).toBeLessThanOrEqual(field.y)
    }
  })

  test('scrolled up to read, the page stays where it is', async ({ page, home }) => {
    await longChat(page, home)
    await page.evaluate(() => (document.documentElement.scrollTop = 100))
    await nextFrames(page)
    await setHeight(page, WITH_KEYBOARD)
    await expect(bar(page)).toHaveCount(0)
    await nextFrames(page)
    expect(await scrollTop(page)).toBe(100)
    await setHeight(page, FULL)
    await expect(bar(page)).toBeVisible()
    await nextFrames(page)
    expect(await scrollTop(page)).toBe(100)
  })

  test('without a message the page does not move', async ({ page, home }) => {
    home.setTicking(false)
    await server(page)
    await openWithCode(page, home)
    await input(page).tap()
    await setHeight(page, WITH_KEYBOARD)
    await expect(bar(page)).toHaveCount(0)
    await nextFrames(page)
    expect(await scrollTop(page)).toBe(0)
  })

  test('a lower window without a focus keeps the bar', async ({ page, home }) => {
    home.setTicking(false)
    await server(page)
    await openWithCode(page, home)
    await page.evaluate(() => (document.activeElement as HTMLElement).blur())
    await setHeight(page, WITH_KEYBOARD)
    await nextFrames(page)
    await expect(bar(page)).toBeVisible()
  })
})

test('the rest of the dashboard works while the assistant does not', async ({ page, home, problems }) => {
  await server(page, 'abort')
  await openWithCode(page, home)
  await ask(page, 'suhu?')
  await expect(page.locator('[data-slot=ask-notice]')).toContainText('Belum bisa menjawab.')
  await goTo(page, 'Kamar')
  await acPanel(page).getByRole('button', { name: 'Matikan AC' }).click()
  await expect(acPanel(page).getByRole('button', { name: /^Bisa dinyalakan/ })).toBeVisible()
  await goTo(page, 'Radar')
  await expect(page.getByText('Diperbarui tiap detik')).toBeVisible()
  home.setTicking(false)
  allowFailedRequests(problems)
})
