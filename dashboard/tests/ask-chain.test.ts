import { afterEach, beforeEach, describe, expect, test, vi } from 'vitest'
import { createChain } from '../server/ask/chain.ts'
import { MODELS, type Model } from '../server/ask/models.ts'
import { gemini, groq, type Provider, type ProviderReply, type Providers } from '../server/ask/providers.ts'

const PROMPT = { system: 's', user: 'u' }
const [FIRST, SECOND, THIRD] = MODELS.map((model) => model.id) as [string, string, string]
const HANGS = 'hangs'
type Script = Record<string, (ProviderReply | typeof HANGS)[]>
const OK: ProviderReply = { text: 'ok' }
const busy: ProviderReply = { problem: 'busy', status: 429 }

/** Each model gives its replies in turn, and its last one again and again. */
function setup(script: Script = {}, providersGiven = ['gemini', 'groq'], models?: readonly Model[]) {
  const asked: { model: string; at: number; signal: AbortSignal }[] = []
  const start = Date.now()
  const provider: Provider = (model, _prompt, signal) => {
    const replies = script[model] ?? [OK]
    const nth = asked.filter((one) => one.model === model).length
    asked.push({ model, at: Date.now() - start, signal })
    const reply = replies[Math.min(nth, replies.length - 1)]!
    return reply === HANGS ? new Promise(() => {}) : Promise.resolve(reply)
  }
  const providers: Providers = Object.fromEntries(providersGiven.map((name) => [name, provider]))
  const chain = createChain(providers, () => Date.now(), models)
  const ask = async (check: (text: string) => string | null = (text) => text) => {
    const result = chain(PROMPT, check, Date.now() + 9000)
    await vi.advanceTimersByTimeAsync(10_000)
    return result
  }
  return { ask, asked, models: () => asked.map((one) => one.model) }
}

beforeEach(() => {
  vi.useFakeTimers()
})
afterEach(() => {
  vi.useRealTimers()
})

test('the order: Groq, Gemini, Gemini', () => {
  expect(MODELS).toEqual([
    { provider: 'groq', id: 'qwen/qwen3.8-27b' },
    { provider: 'gemini', id: 'gemini-3.5-flash-lite' },
    { provider: 'gemini', id: 'gemini-3.1-flash-lite' },
  ])
})

test('the first model that answers ends it', async () => {
  const { ask, models } = setup()
  await expect(ask()).resolves.toEqual({ value: 'ok', model: FIRST })
  expect(models()).toEqual([FIRST])
})

test.each(['timeout', 'network', 'busy', 'server', 'missing', 'empty'] as const)('after "%s" the next model is asked', async (problem) => {
  const { ask, models } = setup({ [FIRST]: [{ problem }] })
  await expect(ask()).resolves.toMatchObject({ model: SECOND })
  expect(models()).toEqual([FIRST, SECOND])
})

test('a provider that throws counts as a network error', async () => {
  const chain = createChain({ groq: () => Promise.reject(new Error('x')), gemini: () => Promise.resolve(OK) }, () => Date.now())
  await expect(chain(PROMPT, (text) => text, Date.now() + 9000)).resolves.toMatchObject({ model: SECOND })
})

test('after an answer that cannot be used the next model is asked', async () => {
  const { ask, models } = setup({ [FIRST]: [{ text: 'bad' }] })
  await expect(ask((text) => (text === 'bad' ? null : text))).resolves.toEqual({ value: 'ok', model: SECOND })
  expect(models()).toEqual([FIRST, SECOND])
})

test('a refused key skips every model of that provider', async () => {
  const { ask, models } = setup({ [FIRST]: [busy], [SECOND]: [{ problem: 'key' }] })
  await expect(ask()).resolves.toMatchObject({ value: null })
  // The third has the same key as the second.
  expect(models()).toEqual([FIRST, SECOND])
})

test('the model before a refused key is the last one, so it gets the retry', async () => {
  const [groqModel, geminiModel, otherGemini] = MODELS as readonly [Model, Model, Model]
  const { ask, models } = setup({ [SECOND]: [{ problem: 'key' }], [FIRST]: [busy] }, undefined, [geminiModel, groqModel, otherGemini])
  await expect(ask()).resolves.toMatchObject({ value: null })
  expect(models()).toEqual([SECOND, FIRST, FIRST])
})

test('Groq answers 429 to every question, and each still gets an answer from Gemini', async () => {
  const groqModel = 'qwen/qwen3.8-27b'
  const geminiModel = 'gemini-3.5-flash-lite'
  const { ask, models } = setup({ [groqModel]: [busy] })
  for (let n = 0; n < 5; n += 1) await expect(ask()).resolves.toEqual({ value: 'ok', model: geminiModel })
  // After two times in a row Groq is left out for 5 minutes, and is then tried again.
  expect(models()).toEqual([groqModel, geminiModel, groqModel, geminiModel, geminiModel, geminiModel, geminiModel])
  await vi.advanceTimersByTimeAsync(5 * 60_000)
  await expect(ask()).resolves.toEqual({ value: 'ok', model: geminiModel })
  expect(models().slice(7)).toEqual([groqModel, geminiModel])
})

test('a request that the server refuses ends it', async () => {
  const { ask, models } = setup({ [FIRST]: [{ problem: 'request' }] })
  await expect(ask()).resolves.toEqual({ value: null, model: FIRST })
  expect(models()).toEqual([FIRST])
})

test('a provider without a key is skipped', async () => {
  const { ask, models } = setup({}, ['gemini'])
  await expect(ask()).resolves.toMatchObject({ model: SECOND })
  expect(models()).toEqual([SECOND])
})

describe('the time', () => {
  test('4 s for a model with another behind it, 9 s for everything', async () => {
    const { ask, asked } = setup({ [FIRST]: [HANGS], [SECOND]: [HANGS], [THIRD]: [HANGS] })
    // 4 s, 4 s, and the 1 s that is left is too little for a third.
    await expect(ask()).resolves.toEqual({ value: null, model: SECOND })
    expect(asked.map(({ at }) => at)).toEqual([0, 4000])
    expect(asked.map(({ signal }) => signal.aborted)).toEqual([true, true])
  })

  test('the last model gets all that is left', async () => {
    const { ask, asked } = setup({ [SECOND]: [HANGS], [THIRD]: [HANGS] }, ['gemini'])
    await expect(ask()).resolves.toEqual({ value: null, model: THIRD })
    expect(asked.map(({ at }) => at)).toEqual([0, 4000])
    expect(asked[1]!.signal.aborted).toBe(true)
  })

  test.each([
    [1500, [FIRST]],
    [1499, []],
  ])('with %d ms left, asked: %j', async (left, expected) => {
    const { asked } = setup()
    const chain = createChain({ groq: async (model) => (asked.push({ model, at: 0, signal: AbortSignal.abort() }), OK) }, () => Date.now())
    await chain(PROMPT, (text) => text, Date.now() + left)
    expect(asked.map(({ model }) => model)).toEqual(expected)
  })
})

describe('one retry', () => {
  test('after 0.4 s, for 429 or 503 of the last model only', async () => {
    const { ask, asked } = setup({ [FIRST]: [busy], [SECOND]: [busy], [THIRD]: [busy, OK] })
    await expect(ask()).resolves.toEqual({ value: 'ok', model: THIRD })
    expect(asked.map(({ model, at }) => [model, at])).toEqual([
      [FIRST, 0],
      [SECOND, 0],
      [THIRD, 0],
      [THIRD, 400],
    ])
  })

  test('only once, and for nothing else', async () => {
    const one = setup({ [FIRST]: [busy], [SECOND]: [busy], [THIRD]: [busy] })
    await expect(one.ask()).resolves.toMatchObject({ value: null })
    expect(one.models()).toEqual([FIRST, SECOND, THIRD, THIRD])
    const other = setup({ [FIRST]: [busy], [SECOND]: [busy], [THIRD]: [{ problem: 'server' }] })
    await other.ask()
    expect(other.models()).toEqual([FIRST, SECOND, THIRD])
  })
})

describe('a model that keeps failing', () => {
  test('is skipped for 5 minutes after two times in a row', async () => {
    const { ask, models } = setup({ [FIRST]: [{ problem: 'server' }] })
    await ask()
    await ask()
    await ask()
    expect(models()).toEqual([FIRST, SECOND, FIRST, SECOND, SECOND])
    await vi.advanceTimersByTimeAsync(5 * 60_000)
    await ask()
    expect(models().slice(5)).toEqual([FIRST, SECOND])
  })

  test('a success in between starts the count again', async () => {
    const { ask, models } = setup({ [FIRST]: [{ problem: 'server' }, OK, { problem: 'server' }] })
    await ask()
    await ask()
    await ask()
    await ask()
    expect(models().filter((model) => model === FIRST)).toHaveLength(4)
  })

  test('when all are skipped, all are asked again', async () => {
    const fail: ProviderReply[] = [{ problem: 'server' }]
    const { ask, models } = setup({ [FIRST]: fail, [SECOND]: fail, [THIRD]: fail })
    await ask()
    await ask()
    await ask()
    expect(models()).toHaveLength(9)
  })
})

describe('the two providers', () => {
  const answerOf = (provider: 'gemini' | 'groq', status: number, body: unknown) => {
    const fetch = vi.fn<typeof globalThis.fetch>(() => Promise.resolve(Response.json(body, { status })))
    const make = provider === 'gemini' ? gemini : groq
    return { fetch, reply: make(fetch, 'key-example')('m', PROMPT, new AbortController().signal) }
  }
  const sentBy = async (provider: 'gemini' | 'groq') => {
    const { fetch, reply } = answerOf(provider, 200, {})
    await reply
    const [url, init] = fetch.mock.calls[0]!
    return { url: String(url), headers: init!.headers as Record<string, string>, body: JSON.parse(String(init!.body)) }
  }

  test('Gemini gets the schema, the lowest thinking, and its key in a header', async () => {
    const { url, headers, body } = await sentBy('gemini')
    expect(url).toBe('https://generativelanguage.googleapis.com/v1beta/models/m:generateContent')
    expect(headers['x-goog-api-key']).toBe('key-example')
    expect(body.generationConfig).toMatchObject({
      responseMimeType: 'application/json',
      thinkingConfig: { thinkingLevel: 'MINIMAL' },
      temperature: 0.2,
      maxOutputTokens: 600,
    })
    expect(body.generationConfig.responseJsonSchema.properties.card.enum).toEqual(['none', 'room', 'ac', 'forecast', 'presence', 'weather'])
    expect(body).not.toHaveProperty('tools')
    expect(body.systemInstruction.parts[0].text).toBe('s')
  })

  test('Groq gets the same schema, strict, without reasoning', async () => {
    const { url, headers, body } = await sentBy('groq')
    expect(url).toBe('https://api.groq.com/openai/v1/chat/completions')
    expect(headers.authorization).toBe('Bearer key-example')
    expect(body).toMatchObject({ reasoning_effort: 'none', reasoning_format: 'hidden', max_completion_tokens: 400 })
    expect(body.response_format.json_schema).toMatchObject({ strict: true })
    expect(body).not.toHaveProperty('tools')
  })

  test('the text of an answer, without thoughts', async () => {
    const parts = [{ text: 'secret thought', thought: true }, { text: 'jawaban' }]
    await expect(answerOf('gemini', 200, { candidates: [{ content: { parts } }] }).reply).resolves.toEqual({ text: 'jawaban' })
    await expect(answerOf('groq', 200, { choices: [{ message: { content: 'jawaban' } }] }).reply).resolves.toEqual({ text: 'jawaban' })
    await expect(answerOf('groq', 200, { choices: [] }).reply).resolves.toEqual({ problem: 'empty' })
  })

  test.each([
    ['gemini', 429, {}, 'busy'],
    ['gemini', 503, {}, 'busy'],
    ['gemini', 500, {}, 'server'],
    ['gemini', 404, {}, 'missing'],
    ['gemini', 401, {}, 'key'],
    ['groq', 403, {}, 'key'],
    ['gemini', 400, { error: { details: [{ reason: 'API_KEY_INVALID' }] } }, 'key'],
    ['gemini', 400, { error: { status: 'INVALID_ARGUMENT' } }, 'request'],
    ['groq', 400, { error: { code: 'model_decommissioned' } }, 'missing'],
    ['groq', 400, { error: { code: 'other' } }, 'request'],
    ['groq', 413, {}, 'request'],
  ] as const)('%s %d %j is "%s"', async (provider, status, body, problem) => {
    await expect(answerOf(provider, status, body).reply).resolves.toEqual({ problem, status })
  })
})
