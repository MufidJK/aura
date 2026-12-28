// Asks one model after the other until one gives a usable answer, within the time for everything.

import { CHAIN, MODELS, type Model } from './models.ts'
import type { Prompt, ProviderReply, Providers } from './providers.ts'

export interface ChainResult<T> {
  /** null: no model gave a usable answer. */
  value: T | null
  /** The last model that was asked, for the log. */
  model: string | null
}

const sleep = (milliseconds: number) => new Promise<void>((resolve) => setTimeout(resolve, milliseconds))

export function createChain(providers: Providers, now: () => number, models: readonly Model[] = MODELS) {
  const health = new Map<string, { failures: number; skipUntil: number }>()
  const isSkipped = (model: Model) => (health.get(model.id)?.skipUntil ?? 0) > now()

  const failed = (model: Model) => {
    const failures = (health.get(model.id)?.failures ?? 0) + 1
    // It stays at the limit, so one more failure after the pause skips it again.
    const skipUntil = failures >= CHAIN.failuresToSkip ? now() + CHAIN.skipMs : 0
    health.set(model.id, { failures, skipUntil })
  }

  async function attempt(model: Model, prompt: Prompt, milliseconds: number): Promise<ProviderReply> {
    const controller = new AbortController()
    let timer: ReturnType<typeof setTimeout> | undefined
    // Also when a provider does not stop for the signal.
    const late = new Promise<ProviderReply>((resolve) => {
      timer = setTimeout(() => {
        controller.abort()
        resolve({ problem: 'timeout' })
      }, milliseconds)
    })
    try {
      const reply = providers[model.provider]!(model.id, prompt, controller.signal)
      return await Promise.race([reply.catch((): ProviderReply => ({ problem: 'network' })), late])
    } finally {
      clearTimeout(timer)
    }
  }

  /** `check` gives null for an answer that cannot be used, and the next model is asked. */
  return async function ask<T>(prompt: Prompt, check: (text: string) => T | null, deadline: number): Promise<ChainResult<T>> {
    const usable = models.filter((model) => providers[model.provider])
    const healthy = usable.filter((model) => !isSkipped(model))
    // When all of them are skipped, they are all asked: a try is better than no answer.
    const order = healthy.length > 0 ? healthy : usable
    const badKeys = new Set<string>()
    let asked: string | null = null

    for (const [index, model] of order.entries()) {
      if (badKeys.has(model.provider)) continue
      const isLast = !order.slice(index + 1).some((next) => !badKeys.has(next.provider))
      let retried = false

      for (;;) {
        const left = deadline - now()
        if (left < CHAIN.minLeftMs) return { value: null, model: asked }
        asked = model.id
        const reply = await attempt(model, prompt, isLast ? left : Math.min(left, CHAIN.perModelMs))

        if ('text' in reply) {
          const value = check(reply.text)
          if (value === null) break
          health.delete(model.id)
          return { value, model: model.id }
        }
        if (reply.problem === 'request') return { value: null, model: model.id }
        if (reply.problem === 'key') badKeys.add(model.provider)
        if (reply.problem === 'busy' && isLast && !retried) {
          retried = true
          await sleep(CHAIN.retryAfterMs)
          continue
        }
        break
      }
      failed(model)
    }
    return { value: null, model: asked }
  }
}
