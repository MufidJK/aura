import { useSyncExternalStore } from 'react'

export type Page = 'room' | 'ask' | 'radar' | 'settings'

/** The page is the last part of the address, so refresh and "back" work without a router. */
export const PAGE_HASH: Record<Page, string> = { room: '#kamar', ask: '#tanya', radar: '#radar', settings: '#pengaturan' }

/** An address that nobody knows shows the room. */
export function pageOf(hash: string): Page {
  const pages = Object.keys(PAGE_HASH) as Page[]
  return pages.find((page) => PAGE_HASH[page] === hash) ?? 'room'
}

function subscribe(listener: () => void) {
  window.addEventListener('hashchange', listener)
  return () => window.removeEventListener('hashchange', listener)
}

export function usePage(): Page {
  return useSyncExternalStore(subscribe, () => pageOf(window.location.hash))
}
