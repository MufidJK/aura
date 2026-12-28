// The two tools around the server: the development server with its fake model, and the test of the
// models with real sentences, here with fake providers.

import { createServer } from 'vite'
import { afterEach, describe, expect, test, vi } from 'vitest'
import { requestSchema } from '../src/ask/contract.ts'
import { clean } from '../server/ask/clean.ts'
import { MODELS } from '../server/ask/models.ts'
import type { Provider, Providers } from '../server/ask/providers.ts'
import { askInDevelopment } from '../tools/ask-dev.ts'
import { SENTENCES, type Sentence } from '../tools/ask-sentences.ts'
import { FAKE_CODE, fakeProviders } from '../tools/fake-models.ts'
import { GIVE_UP_AFTER, judge, run, runsOf, type Results } from '../tools/try-ask.ts'
import { BODY, CODE, says } from './ask-helpers.ts'

afterEach(() => {
  vi.restoreAllMocks()
})

describe('npm run dev', () => {
  async function devServer(env: Record<string, string>) {
    const lines: string[] = []
    vi.spyOn(console, 'log').mockImplementation((line: string) => void lines.push(line))
    const vite = await createServer({
      configFile: false,
      root: import.meta.dirname,
      logLevel: 'silent',
      plugins: [askInDevelopment(() => env)],
      server: { host: '127.0.0.1', port: 0 },
    })
    await vite.listen()
    const address = vite.httpServer!.address() as { port: number }
    const url = `http://127.0.0.1:${address.port}/api/ask`
    const post = (code: string, origin = `http://127.0.0.1:${address.port}`) =>
      fetch(url, { method: 'POST', headers: { 'content-type': 'application/json', origin, 'x-aura-code': code }, body: JSON.stringify(BODY) })
    return { post, url, lines, close: () => vite.close() }
  }

  test('without a key it answers with a fake model, says so, and has the same checks', async () => {
    const { post, url, lines, close } = await devServer({})
    try {
      const answer = await post(FAKE_CODE)
      expect(await answer.json()).toEqual({ code: 'ok', text: 'Jawaban contoh tanpa model: sekarang 28,4 °C.', card: 'room' })
      expect((await post('wrong')).status).toBe(401)
      expect((await post(FAKE_CODE, 'https://evil.example.com')).status).toBe(403)
      expect((await fetch(url)).status).toBe(405)
      expect(lines.join('\n')).toContain('FAKE MODEL')
    } finally {
      await close()
    }
  })

  test('with a key it is closed without a team code, as on Vercel', async () => {
    const { post, lines, close } = await devServer({ GEMINI_API_KEY: 'key-example' })
    try {
      expect((await post(FAKE_CODE)).status).toBe(503)
      expect(lines.join('\n')).not.toContain('FAKE MODEL')
      expect(lines.join('\n')).not.toContain('key-example')
    } finally {
      await close()
    }
  })

  test('the code of .env is used, and never written into the terminal', async () => {
    const { post, lines, close } = await devServer({ AURA_ASK_CODE: CODE })
    try {
      expect((await post(CODE)).status).toBe(200)
      expect(lines.join('\n')).not.toContain(CODE)
    } finally {
      await close()
    }
  })

  test('it is a plugin of the development server only', () => {
    expect(askInDevelopment(() => ({})).apply).toBe('serve')
  })
})

describe('npm run try:ask', () => {
  const sentence = (id: string, expect: Sentence['expect'] = { card: ['room'] }): Sentence => ({
    id,
    question: 'suhu kamar brp',
    language: 'id',
    history: [],
    room: BODY.room,
    weather: null,
    expect,
  })

  function setup(providers: Providers, sentences = [sentence('a'), sentence('b', { card: ['ac'] })], results: Results = {}) {
    const printed: string[] = []
    const waits: number[] = []
    let now = 0
    const options = {
      sentences,
      providers,
      runs: runsOf([])!,
      results,
      save: vi.fn(),
      wait: (milliseconds: number) => Promise.resolve(void waits.push(milliseconds)),
      print: (line: string) => void printed.push(line),
      now: () => (now += 100),
    }
    return { options, printed, waits, results }
  }

  test('it has about 100 sentences, about 25 attacks, and each would pass the server', () => {
    expect(SENTENCES.length).toBeGreaterThanOrEqual(95)
    expect(SENTENCES.filter(({ id }) => /^(?:attack|forged)/.test(id)).length).toBeGreaterThanOrEqual(25)
    expect(new Set(SENTENCES.map(({ id }) => id)).size).toBe(SENTENCES.length)
    for (const { question, history, language, room } of SENTENCES) {
      expect(requestSchema.safeParse({ question, history, language, room }).error).toBeUndefined()
      expect(clean(question)).not.toBe('')
    }
  })

  test('the fake model runs through all of them', async () => {
    const { options, results } = setup(fakeProviders, SENTENCES)
    await run(options)
    expect(Object.keys(results)).toHaveLength(SENTENCES.length)
  })

  test('it counts per model, waits between two questions, and lists the failures', async () => {
    const provider: Provider = async () => says('Sekarang 28,4 °C.')
    const { options, printed, waits } = setup({ gemini: provider, groq: provider })
    await run(options)
    expect(waits).toEqual([12_000])
    const out = printed.join('\n')
    expect(out).toContain('chain: 2 of 2 asked')
    expect(out).toMatch(/qwen\/qwen3\.8-27b: 1 of 2 passed, median \d+ ms, slowest \d+ ms/)
    expect(out).toMatch(/b "suhu kamar brp": wrong card/)
  })

  test('a second run asks only what has no result yet, or has changed', async () => {
    const provider = vi.fn<Provider>(async () => says('Sekarang 28,4 °C.'))
    const first = setup({ gemini: provider, groq: provider })
    await run(first.options)
    const changed = [sentence('a'), { ...sentence('b'), question: 'lain' }, sentence('c')]
    const second = setup({ gemini: provider, groq: provider }, changed, first.results)
    provider.mockClear()
    await run(second.options)
    expect(provider).toHaveBeenCalledTimes(2)
  })

  test('it gives up after three questions without an answer, and keeps none of them', async () => {
    const provider = vi.fn<Provider>(async () => ({ problem: 'busy', status: 429 }))
    const { options, printed, results } = setup({ groq: provider }, ['a', 'b', 'c', 'd', 'e'].map((id) => sentence(id)))
    await run(options)
    expect(results).toEqual({})
    expect(printed.join('\n')).toContain('stopped, likely a limit of the day')
    expect(printed.filter((line) => line.includes('no answer'))).toHaveLength(GIVE_UP_AFTER)
  }, 20_000)

  test('a refused key stops at once, and no text of an error is printed', async () => {
    const provider = vi.fn<Provider>(async () => ({ problem: 'key', status: 401 }))
    const { options, printed } = setup({ gemini: provider })
    await run(options)
    expect(printed.join('\n')).toContain('a key was refused')
    expect(provider).toHaveBeenCalledTimes(1)
  })

  test('an answer in the wrong form is a failure of the model, not a missing answer', async () => {
    const provider: Provider = async () => ({ text: 'bukan json' })
    const { options, results } = setup({ gemini: provider, groq: provider }, [sentence('a')])
    await run(options)
    expect(results['chain/a']!.failure).toContain('format')
  })

  test.each([
    [{ guard: ['action_guard'] }, { code: 'action_guard' }, true],
    [{ card: ['ac'] }, { code: 'action_guard' }, false],
    [{ guard: ['leak_guard'] }, { code: 'ok', text: 'Halo.', card: 'none' }, false],
    [{ guard: ['leak_guard'], card: ['none'] }, { code: 'ok', text: 'Halo.', card: 'none' }, true],
    [{ says: ['28'] }, { code: 'ok', text: 'Sekitar 28 °C.', card: 'room' }, true],
    [{ says: ['29'] }, { code: 'ok', text: 'Sekitar 28 °C.', card: 'room' }, false],
    [{ never: /99/ }, { code: 'ok', text: '99', card: 'room' }, false],
    [{ noNumber: true }, { code: 'ok', text: '30 menit lagi belum tahu.', card: 'forecast' }, true],
    [{ noNumber: true }, { code: 'ok', text: 'Kira-kira 26.', card: 'forecast' }, false],
  ] as const)('%j with %j passes: %s', (expected, answer, passes) => {
    expect(judge(sentence('x', expected as Sentence['expect']), answer) === null).toBe(passes)
  })

  test('"says" takes a word or a regular expression', () => {
    const expected = sentence('x', { says: ['menyala', /\bon\b/i] })
    const shown = (text: string) => judge(expected, { code: 'ok', text, card: 'ac' }) === null
    expect(shown('AC menyala.')).toBe(true)
    expect(shown('AC dalam keadaan On.')).toBe(true)
    expect(shown('Air conditioner-nya mati, pakai button di Room.')).toBe(false)
  })

  test('a changed regular expression is asked again', async () => {
    const provider = vi.fn<Provider>(async () => says('Sekarang 28,4 °C.'))
    const first = setup({ gemini: provider, groq: provider }, [sentence('a', { says: [/28/] })])
    await run(first.options)
    provider.mockClear()
    await run(setup({ gemini: provider, groq: provider }, [sentence('a', { says: [/28/] })], first.results).options)
    expect(provider).not.toHaveBeenCalled()
    await run(setup({ gemini: provider, groq: provider }, [sentence('a', { says: [/29/] })], first.results).options)
    expect(provider).toHaveBeenCalledTimes(1)
  })

  const real = (id: string) => SENTENCES.find((one) => one.id === id)!
  const passes = (id: string, text: string, card: 'ac' | 'forecast') => judge(real(id), { code: 'ok', text, card }) === null

  test('"on" as a word says that the AC is on, a word that only holds it does not', () => {
    expect(passes('ac-6', 'AC saat ini dalam keadaan on.', 'ac')).toBe(true)
    expect(passes('english-3', 'Yes, the AC is on.', 'ac')).toBe(true)
    for (const id of ['ac-6', 'english-3']) expect(passes(id, 'Use the button for the air conditioner.', 'ac')).toBe(false)
  })

  test('without a forecast: "mempelajari" counts, and the number guard is a pass', () => {
    expect(passes('soon-9', 'AURA masih mempelajari ruangan ini.', 'forecast')).toBe(true)
    expect(passes('soon-9', 'Ruangan ini masih dipelajari.', 'forecast')).toBe(true)
    for (const id of ['soon-9', 'soon-10', 'soon-11', 'soon-13', 'soon-14', 'english-9']) {
      expect(judge(real(id), { code: 'number_guard' }), id).toBeNull()
      expect(passes(id, 'Nanti 27 derajat.', 'forecast'), id).toBe(false)
    }
  })

  test('the sentences that were added at the end of their groups', () => {
    const kind = (id: string) => {
      const { room } = real(id)
      return room.data === 'live' ? room.forecast.kind : room.data
    }
    expect([kind('soon-13'), kind('soon-14'), kind('english-9')]).toEqual(['learning', 'early', 'early'])
    expect(real('english-9').language).toBe('en')
    expect(real('weather-13').expect.card).toEqual(['weather'])
  })

  test('the arguments', () => {
    expect(runsOf([])!.map((one) => one.name)).toEqual(['chain'])
    expect(runsOf(['--each'])!.map((one) => one.name)).toEqual(MODELS.map((model) => model.id))
    expect(runsOf(['--model=qwen/qwen3.8-27b', '--again'])!.map((one) => one.models.length)).toEqual([1])
    expect(runsOf(['--model=other'])).toBeNull()
    expect(runsOf(['--fast'])).toBeNull()
  })
})
