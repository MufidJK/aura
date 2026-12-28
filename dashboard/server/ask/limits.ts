// The brakes, with all their numbers. They count in memory, so every instance of the function
// counts for itself: this is a brake and not an exact limit. The firewall rule of Vercel is the
// second one (dashboard/README.md).

export const QUESTIONS_PER_MINUTE = 10
/** A day in UTC. */
export const QUESTIONS_PER_DAY = 200
export const WRONG_CODES = 5
export const WRONG_CODE_WINDOW_MS = 10 * 60_000
export const BLOCK_MS = 10 * 60_000
/** So that many addresses cannot fill the memory. */
const MAX_ADDRESSES = 1000

export function createLimits(now: () => number) {
  const wrong = new Map<string, { times: number[]; blockedUntil: number }>()
  let recent: number[] = []
  let day = ''
  let today = 0

  return {
    /**
     * Counts a wrong code. True: this address has had too many and is blocked. A request with the
     * right code never comes here, so it passes also from a blocked address.
     */
    wrongCode(address: string): boolean {
      const at = now()
      const entry = wrong.get(address) ?? { times: [], blockedUntil: 0 }
      if (at < entry.blockedUntil) return true
      entry.times = [...entry.times.filter((time) => at - time < WRONG_CODE_WINDOW_MS), at]
      if (entry.times.length >= WRONG_CODES) {
        entry.blockedUntil = at + BLOCK_MS
        entry.times = []
      }
      // Deleted first, so that the oldest address is always the first one in the map.
      wrong.delete(address)
      wrong.set(address, entry)
      if (wrong.size > MAX_ADDRESSES) wrong.delete(wrong.keys().next().value!)
      return false
    },

    /** Counts one question of anybody, unless there were too many. */
    question(): 'ok' | 'limit' | 'day_limit' {
      const at = now()
      const date = new Date(at).toISOString().slice(0, 10)
      if (date !== day) {
        day = date
        today = 0
      }
      if (today >= QUESTIONS_PER_DAY) return 'day_limit'
      recent = recent.filter((time) => at - time < 60_000)
      if (recent.length >= QUESTIONS_PER_MINUTE) return 'limit'
      recent.push(at)
      today += 1
      return 'ok'
    },
  }
}
