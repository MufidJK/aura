// One question to the assistant. The checks are in the order of DASHBOARD.md, and nothing that
// costs money or time happens before all of them have passed.

import { createHash, timingSafeEqual } from 'node:crypto'
import { BODY_MAX_BYTES, CODE_HEADER, requestSchema, type AskAnswer } from '../../src/ask/contract.ts'
import { createChain } from './chain.ts'
import { clean } from './clean.ts'
import type { Checked } from './guards.ts'
import { createLimits } from './limits.ts'
import { CHAIN } from './models.ts'
import { prepare } from './question.ts'
import { gemini, groq, type Providers } from './providers.ts'
import { isOn, type Settings } from './settings.ts'
import { createWeather } from './weather.ts'

/** The page inside the Android app: the default of Capacitor. */
export const APP_ORIGIN = 'https://localhost'

export interface AskDeps {
  fetch: typeof fetch
  now: () => number
  log: (line: string) => void
  /** In place of Gemini and Groq: for the tests and the development server. */
  providers?: Providers
  /** The scheme of the own page. Only the development server has no https. */
  scheme?: 'https' | 'http'
}

const sha256 = (value: string) => createHash('sha256').update(value).digest()
/** Both are hashed first, so the comparison takes the same time for every length. */
const sameCode = (given: string, code: string) => timingSafeEqual(sha256(given), sha256(code))

/** null: longer than allowed. It stops reading there, and does not trust Content-Length. */
async function readLimited(request: Request, most: number): Promise<string | null> {
  if (Number(request.headers.get('content-length')) > most) return null
  if (request.body === null) return ''
  const reader = request.body.getReader()
  const chunks: Uint8Array[] = []
  let size = 0
  for (;;) {
    const { done, value } = await reader.read()
    if (done) break
    size += value.byteLength
    if (size > most) {
      await reader.cancel()
      return null
    }
    chunks.push(value)
  }
  return Buffer.concat(chunks).toString('utf8')
}

export function createAsk(settings: Settings, deps: AskDeps) {
  const providers: Providers = deps.providers ?? {
    ...(settings.geminiKey !== null && { gemini: gemini(deps.fetch, settings.geminiKey) }),
    ...(settings.groqKey !== null && { groq: groq(deps.fetch, settings.groqKey) }),
  }
  const limits = createLimits(deps.now)
  const chain = createChain(providers, deps.now)
  const currentWeather = createWeather(settings.place, deps.fetch, deps.now)

  /** 'own': the page from the same address. 'app': the Android app, the only one with CORS. */
  function callerOf(request: Request): 'own' | 'app' | null {
    const origin = request.headers.get('origin')
    if (origin === `${deps.scheme ?? 'https'}://${request.headers.get('host')}`) return 'own'
    return origin === APP_ORIGIN ? 'app' : null
  }

  const corsHeaders = (caller: 'own' | 'app' | null): Record<string, string> =>
    caller === 'app' ? { 'access-control-allow-origin': APP_ORIGIN, vary: 'Origin' } : {}

  async function options(request: Request): Promise<Response> {
    const caller = callerOf(request)
    const headers: Record<string, string> = { 'cache-control': 'no-store', ...corsHeaders(caller) }
    if (caller === 'app') {
      headers['access-control-allow-methods'] = 'POST'
      headers['access-control-allow-headers'] = `content-type, ${CODE_HEADER}`
      headers['access-control-max-age'] = '600'
    }
    return new Response(null, { status: caller === null ? 403 : 204, headers })
  }

  async function post(request: Request): Promise<Response> {
    const started = deps.now()
    const caller = callerOf(request)
    let model: string | null = null

    // One line for each question: never the question, the answer, the code, a key, or an address.
    const reply = (status: number, answer: AskAnswer, outcome: string = answer.code): Response => {
      deps.log(`ask outcome=${outcome} model=${model ?? '-'} ms=${deps.now() - started}`)
      return new Response(JSON.stringify(answer), {
        status,
        headers: {
          'content-type': 'application/json; charset=utf-8',
          'cache-control': 'no-store',
          'x-content-type-options': 'nosniff',
          ...corsHeaders(caller),
        },
      })
    }

    try {
      if (caller === null) return reply(403, { code: 'invalid' }, 'origin')
      if (!isOn(settings)) return reply(503, { code: 'off' })

      const type = request.headers.get('content-type')?.split(';')[0]!.trim().toLowerCase()
      if (type !== 'application/json') return reply(415, { code: 'invalid' }, 'type')
      const body = await readLimited(request, BODY_MAX_BYTES)
      if (body === null) return reply(413, { code: 'invalid' }, 'size')

      if (!sameCode(request.headers.get(CODE_HEADER) ?? '', settings.code!)) {
        // Vercel sets x-real-ip itself. A header that a client can choose would let it go on forever.
        const blocked = limits.wrongCode(request.headers.get('x-real-ip') ?? 'unknown')
        return blocked ? reply(429, { code: 'limit' }, 'blocked') : reply(401, { code: 'code' })
      }
      const turn = limits.question()
      if (turn !== 'ok') return reply(429, { code: turn })

      let asked
      try {
        asked = requestSchema.parse(JSON.parse(body))
      } catch {
        return reply(400, { code: 'invalid' }, 'body')
      }
      // Nothing left to ask after cleaning.
      if (clean(asked.question) === '') return reply(400, { code: 'invalid' }, 'body')

      const weather = await currentWeather()
      const { prompt, check } = prepare(asked, weather)
      const result = await chain<Checked>(prompt, check, started + CHAIN.totalMs)
      model = result.model

      if (result.value === null) return reply(502, { code: 'failed' })
      return reply(200, { ...result.value, ...(weather !== null && { weather }) })
    } catch {
      // No text of the error: it could hold anything, a key too.
      return reply(500, { code: 'failed' }, 'error')
    }
  }

  return { post, options }
}
