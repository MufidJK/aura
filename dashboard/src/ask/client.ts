import { answerSchema, CODE_HEADER, type AskAnswer, type AskRequest } from './contract.ts'

/** The server gives up after 9 s, so this is only for a server that does not answer at all. */
export const CLIENT_TIMEOUT_MS = 12_000

/** A header can only carry plain characters, and a real team code has no others. */
const SENDABLE = /^[\x20-\x7e]+$/

export async function postQuestion(
  url: string,
  fetcher: typeof fetch,
  code: string,
  request: AskRequest,
  signal: AbortSignal,
): Promise<AskAnswer> {
  if (!SENDABLE.test(code)) return { code: 'code' }
  const controller = new AbortController()
  const stop = () => controller.abort()
  signal.addEventListener('abort', stop)
  const timer = setTimeout(stop, CLIENT_TIMEOUT_MS)
  try {
    const response = await fetcher(url, {
      method: 'POST',
      headers: { 'content-type': 'application/json', [CODE_HEADER]: code },
      body: JSON.stringify(request),
      credentials: 'omit',
      cache: 'no-store',
      signal: controller.signal,
    })
    const answer = answerSchema.safeParse(await response.json().catch(() => null))
    if (answer.success) return answer.data
    // The rule in the firewall of Vercel answers with a page of its own.
    return { code: response.status === 429 ? 'limit' : 'failed' }
  } catch {
    return { code: 'failed' }
  } finally {
    clearTimeout(timer)
    signal.removeEventListener('abort', stop)
  }
}
