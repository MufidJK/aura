// The models in the order in which they are asked, and the time they get. Change the chain here.

export type ProviderName = 'gemini' | 'groq'

export interface Model {
  provider: ProviderName
  id: string
}

export const MODELS: readonly Model[] = [
  { provider: 'gemini', id: 'gemini-3.5-flash-lite' },
  // A preview model of Groq: it can be taken away at short notice.
  { provider: 'groq', id: 'qwen/qwen3.8-27b' },
  // Google has announced its end for 7 May 2027.
  { provider: 'gemini', id: 'gemini-3.1-flash-lite' },
]

export const CHAIN = {
  /** For everything together: the weather and all models. The app waits 12 s. */
  totalMs: 9000,
  /** For a model that has another one behind it. */
  perModelMs: 4000,
  /** With less time than this, no further model is asked. */
  minLeftMs: 1500,
  /** Once, for 429 or 503 of the last model. */
  retryAfterMs: 400,
  failuresToSkip: 2,
  skipMs: 5 * 60_000,
} as const
