import { useSyncExternalStore } from 'react'

export const LANGUAGES = ['id', 'en'] as const
export type Language = (typeof LANGUAGES)[number]

/** Each language is written in its own name, so these are not translated. */
export const LANGUAGE_NAMES: Record<Language, string> = { id: 'Bahasa Indonesia', en: 'English' }

const KEY = 'aura.language'

export function isLanguage(value: unknown): value is Language {
  return LANGUAGES.some((language) => language === value)
}

/** Indonesian unless somebody chose another one. The language of the browser is not looked at. */
export function loadLanguage(): Language {
  try {
    const saved = window.localStorage.getItem(KEY)
    return isLanguage(saved) ? saved : 'id'
  } catch {
    return 'id'
  }
}

let current: Language = 'id'
const listeners = new Set<(language: Language) => void>()

export const getLanguage = (): Language => current

/** Also for the words (text.ts), which hear it before any part of the page does. */
export function onLanguage(listener: (language: Language) => void): () => void {
  listeners.add(listener)
  return () => void listeners.delete(listener)
}

/** public/theme.js writes `lang` for a saved language, before the first paint. */
export function applyLanguage(language: Language): void {
  document.documentElement.lang = language
  if (language === current) return
  current = language
  for (const listener of listeners) listener(language)
}

export function chooseLanguage(language: Language): void {
  applyLanguage(language)
  try {
    if (language === 'id') window.localStorage.removeItem(KEY)
    else window.localStorage.setItem(KEY, language)
  } catch {
    // Without storage the choice lasts until the page is closed.
  }
}

/** Draws a component again when the language changes. A `memo` component needs it for that. */
export const useLanguage = (): Language => useSyncExternalStore(onLanguage, getLanguage)
