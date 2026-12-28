import { act, cleanup, renderHook } from '@testing-library/react'
import { afterEach, expect, test } from 'vitest'
import { pageOf, usePage } from './navigation.ts'

afterEach(() => {
  cleanup()
  window.location.hash = ''
})

test.each([
  ['', 'room'],
  ['#kamar', 'room'],
  ['#pengaturan', 'settings'],
  ['#radar', 'radar'],
  ['#tanya', 'ask'],
  ['#riwayat', 'room'],
  ['#constructor', 'room'],
])('%j shows %s', (hash, page) => {
  expect(pageOf(hash)).toBe(page)
})

test('follows the address', () => {
  const { result } = renderHook(usePage)
  expect(result.current).toBe('room')
  act(() => {
    window.location.hash = '#pengaturan'
    window.dispatchEvent(new HashChangeEvent('hashchange'))
  })
  expect(result.current).toBe('settings')
})
