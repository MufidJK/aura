// A server of the assistant with fake services, for the tests. Every value here is made up.

import { vi } from 'vitest'
import { CODE_HEADER, type AskAnswer, type AskRequest } from '../src/ask/contract.ts'
import { createAsk } from '../server/ask/handler.ts'
import type { Prompt, ProviderReply, Providers } from '../server/ask/providers.ts'
import { readSettings } from '../server/ask/settings.ts'

export const CODE = 'kode-uji-yang-cukup-panjang-1234'
export const HOST = 'aura.example.com'
export const ENV = { AURA_ASK_CODE: CODE, GEMINI_API_KEY: 'gemini-key-example', GROQ_API_KEY: 'groq-key-example' }

export const BODY: AskRequest = {
  question: 'suhu kamar brp',
  history: [],
  language: 'id',
  room: {
    data: 'live',
    temperatureC: 28.4,
    humidityPct: 64,
    ac: { power: 'on', confirmed: true },
    forecast: { kind: 'forecast', temperatureC: 26.1, lowC: 25.4, highC: 26.8 },
  },
}

export const says = (text: string, card = 'room'): ProviderReply => ({ text: JSON.stringify({ text, card }) })

interface Post {
  body?: unknown
  /** The body as text, in place of `body`. */
  raw?: string
  origin?: string | null
  type?: string
  code?: string | null
  headers?: Record<string, string>
}

export function request({ body = BODY, raw, origin = `https://${HOST}`, type = 'application/json', code = CODE, headers = {} }: Post = {}) {
  return new Request(`https://${HOST}/api/ask`, {
    method: 'POST',
    headers: {
      host: HOST,
      'content-type': type,
      ...(origin !== null && { origin }),
      ...(code !== null && { [CODE_HEADER]: code }),
      ...headers,
    },
    body: raw ?? JSON.stringify(body),
  })
}

export interface Setup {
  env?: Record<string, string>
  reply?: (model: string, prompt: Prompt) => ProviderReply | Promise<ProviderReply>
  fetch?: typeof fetch
}

export function server({ env = ENV, reply = () => says('Sekarang 28,4 °C.'), fetch }: Setup = {}) {
  const clock = { now: Date.UTC(2026, 11, 28, 12) }
  const log: string[] = []
  const asked = vi.fn(async (model: string, prompt: Prompt, _signal: AbortSignal) => reply(model, prompt))
  const fetcher = vi.fn(fetch ?? (() => Promise.reject(new Error('This test calls nothing'))))
  const providers: Providers = { gemini: asked, groq: asked }
  const ask = createAsk(readSettings(env), {
    fetch: fetcher as typeof globalThis.fetch,
    now: () => clock.now,
    log: (line) => log.push(line),
    providers,
  })

  async function send(post: Post = {}) {
    const response = await ask.post(request(post))
    return { status: response.status, headers: response.headers, answer: (await response.json()) as AskAnswer }
  }

  return { ask, send, clock, log, asked, fetch: fetcher }
}
