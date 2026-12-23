import { useSyncExternalStore } from 'react'

export type Page = 'room' | 'settings'

/** The page is the last part of the address, so refresh and "back" work without a router. */
export const PAGE_HASH: Record<Page, string> = { room: '#kamar', settings: '#pengaturan' }

/** An address that nobody knows shows the room. */
export const pageOf = (hash: string): Page => (hash === PAGE_HASH.settings ? 'settings' : 'room')

function subscribe(listener: () => void) {
  window.addEventListener('hashchange', listener)
  return () => window.removeEventListener('hashchange', listener)
}

export function usePage(): Page {
  return useSyncExternalStore(subscribe, () => pageOf(window.location.hash))
}
