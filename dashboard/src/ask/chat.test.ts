import { afterEach, describe, expect, test, vi } from 'vitest'
import * as fx from '../contract/fixtures.ts'
import type { DeviceMessage } from '../contract/messages.ts'
import { initialDeviceState, reduce, type DeviceState } from '../device/reduce.ts'
import { id } from '../text/id.ts'
import { applyLanguage } from '../text/language.ts'
import { text } from '../text/text.ts'
import { askUrl, canAsk } from './address.ts'
import { cardOf, dataUsed } from './cards.ts'
import { CLIENT_TIMEOUT_MS, postQuestion } from './client.ts'
import { requestSchema, type AskAnswer, type AskRequest, type Weather } from './contract.ts'
import { roomOf } from './room.ts'
import { testChat } from './test-chat.ts'

const T0 = 1798790400_000
type Step = [DeviceMessage['kind'], object, boolean?]
const online: Step = ['status', fx.online, true]
// Somebody is in the room, at a distance, with the lamp on: nothing of that may leave the page.
const telemetry: Step = ['telemetry', { ...fx.telemetry, temp_c: 28.44, humidity_pct: 64.4, lux: 731, radar: { ...fx.telemetry.radar, still_cm: 187 } }]
const acOn: Step = ['state', { ...fx.state, ac: { ...fx.state.ac, confirmed: true } }, true]
const event: Step = ['event', fx.autoOff]

const play = (steps: Step[]) =>
  steps.reduce<DeviceState>(
    (state, [kind, body, retained = false]) => reduce(state, { kind, body } as DeviceMessage, T0, retained),
    initialDeviceState,
  )
const ROOM = play([online, telemetry, acOn, event])
const live = (device = ROOM, connected = true) => ({ device, connected })
const WEATHER: Weather = { temperatureC: 27, humidityPct: 80, precipitationMm: 0, condition: 'cloudy' }

const respond = (body: unknown, status = 200) => Promise.resolve(new Response(JSON.stringify(body), { status }))

/** A chat with a code, and a server that answers with each of the given answers in turn. */
function setup(answers: (AskAnswer | unknown)[] = [], device = ROOM) {
  const sent: { url: string; headers: Record<string, string>; body: AskRequest }[] = []
  const fetch = vi.fn((url: string | URL | Request, init?: RequestInit) => {
    sent.push({ url: String(url), headers: init!.headers as Record<string, string>, body: JSON.parse(String(init!.body)) })
    return respond(answers[sent.length - 1] ?? { code: 'ok', text: 'Baik.', card: 'none' })
  })
  let stored: string | null = null
  const codes = {
    load: () => stored,
    save: vi.fn((code: string) => void (stored = code)),
    clear: vi.fn(() => void (stored = null)),
  }
  const chat = testChat({ fetch, codes, live: () => live(device), now: () => T0 })
  const ask = async (question: string) => {
    chat.setDraft(question)
    await chat.send()
  }
  return { chat, ask, sent, fetch, codes, stored: () => stored }
}

afterEach(() => {
  vi.useRealTimers()
})

describe('what goes to the server', () => {
  test('only the question, the words of the chat, the language, and these numbers of the room', async () => {
    const { chat, ask, sent } = setup([{ code: 'ok', text: 'Ada orang di kamar, lihat kartu.', card: 'presence' }])
    chat.saveCode('kode-tim-untuk-uji-coba-123')
    await ask('ada orang ga?')
    await ask('suhu?')

    const { url, headers, body } = sent[1]!
    expect(url).toBe('/api/ask')
    expect(headers).toEqual({ 'content-type': 'application/json', 'x-aura-code': 'kode-tim-untuk-uji-coba-123' })
    expect(requestSchema.safeParse(body).success).toBe(true)
    expect(Object.keys(body).sort()).toEqual(['history', 'language', 'question', 'room'])
    expect(body.room).toEqual({
      data: 'live',
      temperatureC: 28.4,
      humidityPct: 64,
      ac: { power: 'on', confirmed: true },
      forecast: { kind: 'none' },
    })
    // The card of the first answer says where somebody sits. It stays here.
    expect(chat.getSnapshot().messages[1]!.card!.lines.join()).toContain('1,9')
    expect(body.history).toEqual([
      { role: 'user', text: 'ada orang ga?' },
      { role: 'assistant', text: 'Ada orang di kamar, lihat kartu.' },
    ])
    const raw = JSON.stringify(body)
    for (const secret of ['occupied', 'presence', 'still', 'radar', '187', '1,9', '1.9', '731', 'lux', 'auto_off', 'aura-01', 'email', '1798790400', 'source', 'button']) {
      expect(raw).not.toContain(secret)
    }
  })

  test('at most six earlier messages of at most 300 characters', async () => {
    const long = 'a'.repeat(300)
    const { chat, ask, sent } = setup()
    chat.saveCode('kode')
    for (let n = 1; n <= 5; n += 1) await ask(`${n} ${long}`.slice(0, 300))
    const { history } = sent[4]!.body
    expect(history).toHaveLength(6)
    expect(history[0]!.text.startsWith('2 ')).toBe(true)
    expect(history.every(({ text }) => text.length <= 300)).toBe(true)
  })

  test.each([
    ['offline', live(play([online, telemetry, acOn, ['status', fx.offline]]))],
    ['old', live(ROOM, false)],
    ['waiting', live(play([online]))],
  ] as const)('no number and no AC state when the data is %s', (data, given) => {
    expect(roomOf(given.device, T0, given.connected)).toEqual({ data })
  })

  test('data older than the limit is old', () => {
    expect(roomOf(ROOM, T0 + 10 * 60_000, true)).toEqual({ data: 'old' })
  })

  test('a sensor that gives nothing, and a number that cannot be right, are left out', () => {
    const broken = play([online, ['telemetry', { ...fx.telemetry, temp_ok: false, humidity_pct: 140 }]])
    expect(roomOf(broken, T0, true)).toMatchObject({ temperatureC: null, humidityPct: null, ac: { power: 'unknown' } })
  })
})

describe('the answer', () => {
  test('its card comes from the live data of the app, not from the words', async () => {
    const { chat, ask } = setup([{ code: 'ok', text: 'Suhu kamar 40 °C.', card: 'room' }])
    chat.saveCode('kode')
    await ask('suhu?')
    const [question, answer] = chat.getSnapshot().messages
    expect(question).toMatchObject({ role: 'user', text: 'suhu?', card: null })
    expect(answer!.card).toMatchObject({ kind: 'room', title: '28,4 °C' })
    expect(chat.getSnapshot().said!.text).toContain('Suhu kamar 40 °C.')
  })

  test.each([
    ['number_guard', 'room'],
    ['action_guard', null],
    ['leak_guard', null],
  ] as const)('%s shows the fixed sentence of the app', async (code, card) => {
    const { chat, ask } = setup([{ code }])
    chat.saveCode('kode')
    await ask('x')
    const answer = chat.getSnapshot().messages[1]!
    expect(answer.text).toBe(id.ask.guards[code])
    expect(answer.card?.kind ?? null).toBe(card)
  })

  test('the weather of an answer is kept for the list and the card', async () => {
    const { chat, ask } = setup([{ code: 'ok', text: 'Berawan.', card: 'weather', weather: WEATHER }, { code: 'ok', text: 'Ya.', card: 'none' }])
    chat.saveCode('kode')
    await ask('cuaca?')
    await ask('oke')
    expect(chat.getSnapshot().messages[1]!.card).toMatchObject({ title: 'sekitar 27 °C, berawan', source: true })
    expect(chat.getSnapshot().weather).toEqual(WEATHER)
  })

  test.each(['limit', 'day_limit', 'off', 'failed', 'invalid'] as const)('%s keeps the question in the input', async (code) => {
    const { chat, ask } = setup([{ code }])
    chat.saveCode('kode')
    await ask('suhu?')
    expect(chat.getSnapshot()).toMatchObject({ messages: [], draft: 'suhu?', notice: code, pending: null, hasCode: true })
  })

  test('a wrong code is removed and asked for again', async () => {
    const { chat, ask, stored } = setup([{ code: 'code' }])
    chat.saveCode('salah')
    await ask('suhu?')
    expect(stored()).toBeNull()
    expect(chat.getSnapshot()).toMatchObject({ hasCode: false, notice: 'code', draft: 'suhu?' })
  })

  test('nothing is sent without a code, without a question, or while an answer is on its way', async () => {
    const { chat, ask, fetch } = setup()
    await ask('suhu?')
    chat.saveCode('   ')
    await ask('suhu?')
    expect(fetch).not.toHaveBeenCalled()

    chat.saveCode('kode')
    await ask('   ')
    expect(fetch).not.toHaveBeenCalled()

    chat.setDraft('satu')
    const first = chat.send()
    chat.setDraft('dua')
    await chat.send()
    await first
    expect(fetch).toHaveBeenCalledTimes(1)
  })

  test('after a logout nothing stays, and an answer that comes later is dropped', async () => {
    const { chat, ask, stored } = setup()
    chat.saveCode('kode')
    await ask('suhu?')
    chat.setDraft('lagi')
    const pending = chat.send()
    chat.reset()
    await pending
    expect(chat.getSnapshot()).toEqual({ messages: [], draft: '', pending: null, notice: null, hasCode: false, weather: null, said: null })
    expect(stored()).toBeNull()
  })
})

describe('the request', () => {
  const request: AskRequest = { question: 'x', history: [], language: 'id', room: { data: 'old' } }
  const send = (fetch: typeof globalThis.fetch, code = 'kode') =>
    postQuestion('/api/ask', fetch, code, request, new AbortController().signal)

  test('it stops after 12 seconds', async () => {
    vi.useFakeTimers()
    const hangs: typeof fetch = (_url, init) =>
      new Promise((_resolve, reject) => init!.signal!.addEventListener('abort', () => reject(new Error('aborted'))))
    const answer = send(hangs)
    await vi.advanceTimersByTimeAsync(CLIENT_TIMEOUT_MS)
    expect(CLIENT_TIMEOUT_MS).toBe(12_000)
    await expect(answer).resolves.toEqual({ code: 'failed' })
  })

  test.each([
    ['a page of the firewall', () => Promise.resolve(new Response('<h1>429</h1>', { status: 429 })), 'limit'],
    ['a page of an error', () => Promise.resolve(new Response('<h1>500</h1>', { status: 500 })), 'failed'],
    ['an answer with an unknown code', () => respond({ code: 'new' }), 'failed'],
    ['no network', () => Promise.reject(new Error('offline')), 'failed'],
  ])('%s', async (_name, fetch, code) => {
    await expect(send(fetch as typeof globalThis.fetch)).resolves.toEqual({ code })
  })

  test('a code that no header can carry is wrong without a request', async () => {
    const fetch = vi.fn()
    await expect(send(fetch, 'kode 🔑')).resolves.toEqual({ code: 'code' })
    expect(fetch).not.toHaveBeenCalled()
  })

  test('the app calls the online page, and the home network has no server', () => {
    expect(askUrl('android')).toBe('https://aura-bipang.vercel.app/api/ask')
    expect(askUrl('production')).toBe('/api/ask')
    expect(canAsk({ protocol: 'https:', hostname: 'aura-bipang.vercel.app' })).toBe(true)
    expect(canAsk({ protocol: 'http:', hostname: 'localhost' })).toBe(true)
    expect(canAsk({ protocol: 'http:', hostname: '192.168.1.10' })).toBe(false)
    expect(canAsk({ protocol: 'http:', hostname: 'aura.local' })).toBe(false)
  })
})

describe('the list and the cards', () => {
  test('the short line and the facts', () => {
    const used = dataUsed(live(), WEATHER, T0)
    expect(used.summary).toBe('28,4 °C, AC menyala')
    expect(used.facts).toEqual([
      { name: 'Suhu kamar', value: '28,4 °C' },
      { name: 'Kelembapan', value: '64%' },
      { name: 'AC', value: 'Menyala' },
      { name: '30 menit lagi', value: 'Belum ada' },
      { name: 'Di luar', value: 'sekitar 27 °C, berawan' },
    ])
    expect(dataUsed(live(ROOM, false), null, T0)).toEqual({ summary: 'Data lama', why: id.ask.leftOut.old, facts: [] })
  })

  test.each([
    {
      language: 'id',
      source: 'Perkiraan cuaca dari Open-Meteo',
      room: '28,4 °C',
      outside: [
        'sekitar 31 °C, mungkin gerimis',
        'sekitar 31 °C, mungkin hujan',
        'sekitar 31 °C, mungkin hujan deras',
        'sekitar 31 °C, mungkin badai petir',
        'sekitar 31 °C, cerah berawan',
      ],
    },
    {
      language: 'en',
      source: 'Weather estimate from Open-Meteo',
      room: '28.4 °C',
      outside: [
        'about 31 °C, maybe drizzle',
        'about 31 °C, maybe rain',
        'about 31 °C, maybe heavy rain',
        'about 31 °C, maybe a thunderstorm',
        'about 31 °C, partly cloudy',
      ],
    },
  ] as const)('the weather outside is an estimate and the room is not, in "$language"', ({ language, source, room, outside }) => {
    // A change of language is also written on the page, and there is no page here.
    vi.stubGlobal('document', { documentElement: {} })
    applyLanguage(language)
    try {
      const conditions = ['drizzle', 'rain', 'heavy_rain', 'storm', 'partly_cloudy'] as const
      conditions.forEach((condition, index) => {
        const weather = { ...WEATHER, temperatureC: 31, condition }
        const { facts } = dataUsed(live(), weather, T0)
        expect(facts[0]!.value).toBe(room)
        expect(facts.at(-1)!.value).toBe(outside[index])
        expect(cardOf('weather', live(), weather, T0)!.title).toBe(outside[index])
      })
      expect(text.ask.weatherSource).toBe(source)
    } finally {
      applyLanguage('id')
      vi.unstubAllGlobals()
    }
  })

  test('the presence card says the same as the page Kamar, and no card can act', () => {
    expect(cardOf('presence', live(), null, T0)).toEqual({
      kind: 'presence',
      title: 'Ada orang',
      lines: ['Diam, 1,9 m dari alat'],
    })
    expect(cardOf('none', live(), null, T0)).toBeNull()
    for (const kind of ['room', 'ac', 'forecast', 'weather'] as const) {
      expect(Object.keys(cardOf(kind, live(), WEATHER, T0)!).every((key) => ['kind', 'title', 'lines', 'source'].includes(key))).toBe(true)
    }
  })
})
