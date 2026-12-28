// Only for the tests, so no part of the app imports it: every word of a language, to see that
// both languages have the same texts and that no Indonesian word is left in the English one.

import { en } from './en.ts'
import { id } from './id.ts'

/** Words that are right in both languages. A new one has to be added here on purpose. */
export const SHARED_WORDS: readonly string[] = [
  'ac',
  'android',
  'aura',
  'broker',
  'c',
  'data',
  'email',
  'firmware',
  'gemini',
  'google',
  'groq',
  'hlkradartool',
  'https',
  'info',
  'internet',
  'laptop',
  'lux',
  'm',
  'meteo',
  'mode',
  'offline',
  'online',
  'open',
  'per',
  'radar',
  'remote',
  'sensor',
  'server',
  'status',
  'update',
  'usb',
  'v',
  'wifi',
  'wss',
]

/** For the texts that take fixed words instead of numbers. */
const ARGUMENTS: Record<string, unknown[]> = {
  'ac.change': ['on', 'app'],
  'ac.refused': ['off', ''],
  'events.acChanged': ['on', ''],
}

/** Each text by its path, with the functions called. */
export function everyText(words: object, path = ''): Map<string, string> {
  const found = new Map<string, string>()
  for (const [key, value] of Object.entries(words) as [string, unknown][]) {
    const at = path === '' ? key : `${path}.${key}`
    if (typeof value === 'string') found.set(at, value)
    else if (typeof value === 'function') {
      const call = value as (...args: unknown[]) => string
      found.set(at, call(...(ARGUMENTS[at] ?? [2, 5])))
    } else for (const [inner, text] of everyText(value as object, at)) found.set(inner, text)
  }
  return found
}

export const wordsOf = (text: string): string[] => text.toLowerCase().match(/\p{L}+/gu) ?? []

const vocabulary = (words: object): Set<string> => new Set([...everyText(words).values()].flatMap(wordsOf))

/** The words of the Indonesian texts that have no business on an English page. */
export function indonesianWords(): Set<string> {
  return new Set([...vocabulary(id)].filter((word) => !SHARED_WORDS.includes(word)))
}

/** What the two languages have in common. */
export function wordsInBoth(): string[] {
  const english = vocabulary(en)
  return [...vocabulary(id)].filter((word) => english.has(word)).sort()
}
