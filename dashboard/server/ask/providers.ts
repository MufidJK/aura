// Gemini and Groq over `fetch`. Only the kind of a problem leaves this file: no error text of a
// provider goes to a client or into a log.

import { ANSWER_SCHEMA } from './prompt.ts'
import type { ProviderName } from './models.ts'

export interface Prompt {
  system: string
  user: string
}

export type Problem =
  | 'timeout'
  | 'network'
  /** 429 or 503. */
  | 'busy'
  | 'server'
  /** The model does not exist, or not any more. */
  | 'missing'
  /** The key is wrong: the other models of this provider would say the same. */
  | 'key'
  /** Our request is wrong, so asking another model does not help. */
  | 'request'
  | 'empty'

export type ProviderReply = { text: string } | { problem: Problem; status?: number }
export type Provider = (model: string, prompt: Prompt, signal: AbortSignal) => Promise<ProviderReply>
export type Providers = Partial<Record<ProviderName, Provider>>

export const GEMINI_URL = 'https://generativelanguage.googleapis.com/v1beta/models'
export const GROQ_URL = 'https://api.groq.com/openai/v1/chat/completions'

const TEMPERATURE = 0.2

/** The parts of an error answer that decide what happens next. */
interface ErrorBody {
  error?: { code?: unknown; details?: { reason?: unknown }[] }
}

function problemOf(provider: ProviderName, status: number, body: ErrorBody | null): Problem {
  if (status === 429 || status === 503) return 'busy'
  if (status === 401 || status === 403) return 'key'
  if (status === 404) return 'missing'
  if (status === 408 || status >= 500) return 'server'
  if (status === 400) {
    // Google answers a wrong or old key with 400 and not with 401.
    const details = body?.error?.details
    if (provider === 'gemini' && Array.isArray(details) && details.some((d) => d?.reason === 'API_KEY_INVALID')) {
      return 'key'
    }
    if (provider === 'groq' && body?.error?.code === 'model_decommissioned') return 'missing'
  }
  return 'request'
}

async function post(
  fetcher: typeof fetch,
  provider: ProviderName,
  url: string,
  headers: Record<string, string>,
  body: object,
  signal: AbortSignal,
  textOf: (answer: any) => unknown,
): Promise<ProviderReply> {
  try {
    const response = await fetcher(url, {
      method: 'POST',
      headers: { 'content-type': 'application/json', ...headers },
      body: JSON.stringify(body),
      signal,
    })
    const answer: unknown = await response.json().catch(() => null)
    if (!response.ok) {
      return { problem: problemOf(provider, response.status, answer as ErrorBody | null), status: response.status }
    }
    const text = textOf(answer)
    return typeof text === 'string' && text !== '' ? { text } : { problem: 'empty' }
  } catch {
    return { problem: signal.aborted ? 'timeout' : 'network' }
  }
}

export const gemini =
  (fetcher: typeof fetch, key: string): Provider =>
  (model, { system, user }, signal) =>
    post(
      fetcher,
      'gemini',
      `${GEMINI_URL}/${model}:generateContent`,
      { 'x-goog-api-key': key },
      {
        systemInstruction: { parts: [{ text: system }] },
        contents: [{ role: 'user', parts: [{ text: user }] }],
        generationConfig: {
          responseMimeType: 'application/json',
          responseJsonSchema: ANSWER_SCHEMA,
          // The lowest level that the two flash-lite models accept.
          thinkingConfig: { thinkingLevel: 'MINIMAL' },
          temperature: TEMPERATURE,
          // It counts the thinking too, so it has more room than the answer needs.
          maxOutputTokens: 600,
        },
      },
      signal,
      (answer) => {
        const parts: { text?: unknown; thought?: boolean }[] = answer?.candidates?.[0]?.content?.parts ?? []
        return parts.map((part) => (part.thought || typeof part.text !== 'string' ? '' : part.text)).join('')
      },
    )

export const groq =
  (fetcher: typeof fetch, key: string): Provider =>
  (model, { system, user }, signal) =>
    post(
      fetcher,
      'groq',
      GROQ_URL,
      { authorization: `Bearer ${key}` },
      {
        model,
        messages: [
          { role: 'system', content: system },
          { role: 'user', content: user },
        ],
        response_format: { type: 'json_schema', json_schema: { name: 'aura_answer', strict: true, schema: ANSWER_SCHEMA } },
        reasoning_effort: 'none',
        reasoning_format: 'hidden',
        temperature: TEMPERATURE,
        max_completion_tokens: 400,
      },
      signal,
      (answer) => answer?.choices?.[0]?.message?.content,
    )
