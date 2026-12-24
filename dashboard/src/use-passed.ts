import { useEffect, useState } from 'react'

const LOOK_MS = 250

/** Also when the clock was set back: then nobody knows how old it is. */
const hasPassed = (since: number, ms: number) => Math.abs(Date.now() - since) >= ms

/**
 * Whether `since` is at least `ms` ago. It draws only when the answer changes. It looks at the
 * clock again and again, because a timer stands still while the laptop sleeps.
 */
export function usePassed(since: number | null, ms: number): boolean {
  const [passed, setPassed] = useState(() => (since !== null && hasPassed(since, ms) ? since : null))

  useEffect(() => {
    if (since === null) return
    const look = () => setPassed(hasPassed(since, ms) ? since : null)
    look()
    const timer = setInterval(look, LOOK_MS)
    document.addEventListener('visibilitychange', look)
    return () => {
      clearInterval(timer)
      document.removeEventListener('visibilitychange', look)
    }
  }, [since, ms])

  return since !== null && passed === since
}
