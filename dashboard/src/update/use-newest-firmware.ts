import { useCallback, useEffect, useState } from 'react'
import { fetchNewestFirmware } from './releases.ts'

export type NewestFirmware = { kind: 'checking' } | { kind: 'failed' } | { kind: 'known'; version: string | null }

/** Asks GitHub once when the page opens, and again only when somebody asks for it. */
export function useNewestFirmware(): { newest: NewestFirmware; checkAgain: () => void } {
  const [attempt, setAttempt] = useState(0)
  const [newest, setNewest] = useState<NewestFirmware>({ kind: 'checking' })

  useEffect(() => {
    const stop = new AbortController()
    fetchNewestFirmware(stop.signal).then(
      (version) => {
        if (!stop.signal.aborted) setNewest({ kind: 'known', version })
      },
      () => {
        if (!stop.signal.aborted) setNewest({ kind: 'failed' })
      },
    )
    return () => stop.abort()
  }, [attempt])

  const checkAgain = useCallback(() => {
    setNewest({ kind: 'checking' })
    setAttempt((count) => count + 1)
  }, [])
  return { newest, checkAgain }
}
