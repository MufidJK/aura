import { readFileSync } from 'node:fs'
import { afterEach, beforeEach, describe, expect, test, vi } from 'vitest'
import { applyTheme, chooseTheme, loadTheme } from './theme.ts'

const page = readFileSync('index.html', 'utf8')
const beforePaint = readFileSync('public/theme.js', 'utf8')
const runBeforePaint = () => new Function(beforePaint)()

const reset = () => {
  document.head.innerHTML = page.match(/<meta name="(color-scheme|theme-color)".*\/>/g)!.join('')
  delete document.documentElement.dataset.theme
}
const look = () => ({
  theme: document.documentElement.dataset.theme,
  scheme: document.querySelector('meta[name="color-scheme"]')!.getAttribute('content'),
  colors: [...document.querySelectorAll('meta[name="theme-color"]')].map((tag) => tag.getAttribute('media')),
})

beforeEach(reset)
afterEach(() => {
  vi.restoreAllMocks()
  localStorage.clear()
})

test('nothing saved: the system decides', () => {
  const untouched = look()
  expect(untouched.colors).toEqual(['(prefers-color-scheme: light)', '(prefers-color-scheme: dark)'])
  expect(loadTheme()).toBe('system')
  runBeforePaint()
  expect(look()).toEqual(untouched)
  applyTheme('dark')
  applyTheme('system')
  expect(look()).toEqual(untouched)
})

test.each(['light', 'dark'] as const)('%s: saved, and the script before the first paint does the same', (theme) => {
  chooseTheme(theme)
  const chosen = look()
  expect(chosen).toEqual({ theme, scheme: theme, colors: theme === 'light' ? ['all', 'not all'] : ['not all', 'all'] })
  reset()
  expect(loadTheme()).toBe(theme)
  runBeforePaint()
  expect(look()).toEqual(chosen)
})

test('a broken value is the system theme, for both', () => {
  localStorage.setItem('aura.theme', 'dark"><script>')
  const untouched = look()
  expect(loadTheme()).toBe('system')
  runBeforePaint()
  expect(look()).toEqual(untouched)
})

describe('storage is blocked', () => {
  beforeEach(() => {
    vi.spyOn(window, 'localStorage', 'get').mockImplementation(() => {
      throw new Error('blocked')
    })
  })
  test('the choice still works for the open page', () => {
    chooseTheme('dark')
    expect(look().theme).toBe('dark')
    expect(loadTheme()).toBe('system')
    expect(runBeforePaint).not.toThrow()
  })
})
