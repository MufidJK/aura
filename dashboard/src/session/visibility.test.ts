import { afterEach, beforeEach, expect, test, vi } from 'vitest'
import { createVisibility } from './visibility.ts'

let page: EventTarget & { visibilityState: string }
beforeEach(() => {
  page = Object.assign(new EventTarget(), { visibilityState: 'visible' })
  vi.stubGlobal('document', page)
})
afterEach(() => void vi.unstubAllGlobals())

test('says whether the tab is visible, now and after each change, until the listening ends', () => {
  const visibility = createVisibility()
  const seen: boolean[] = []
  const stop = visibility.onChange(() => seen.push(visibility.isVisible()))
  expect(visibility.isVisible()).toBe(true)
  for (const state of ['hidden', 'visible']) {
    page.visibilityState = state
    page.dispatchEvent(new Event('visibilitychange'))
  }
  expect(seen).toEqual([false, true])
  stop()
  page.dispatchEvent(new Event('visibilitychange'))
  expect(seen).toHaveLength(2)
})
