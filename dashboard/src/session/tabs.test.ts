import { afterEach, expect, test, vi } from 'vitest'
import { createTabs } from './tabs.ts'

const closers: (() => void)[] = []
afterEach(() => {
  for (const close of closers.splice(0)) close()
  vi.unstubAllGlobals()
})
const tab = () => {
  const heard = vi.fn()
  const own = createTabs()
  closers.push(own.onLogout(heard))
  return { ...own, heard }
}

test('the other tabs hear a logout, the own one does not', async () => {
  const [first, second, third] = [tab(), tab(), tab()]
  first.tellLogout()
  await vi.waitFor(() => expect(second.heard).toHaveBeenCalledOnce())
  await vi.waitFor(() => expect(third.heard).toHaveBeenCalledOnce())
  expect(first.heard).not.toHaveBeenCalled()
})

test('any other message is ignored', async () => {
  const listener = tab()
  const channel = new BroadcastChannel('aura.session')
  closers.push(() => channel.close())
  channel.postMessage({ type: 'login' })
  channel.postMessage('logout')
  await vi.waitFor(() => expect(listener.heard).toHaveBeenCalledOnce())
})

test('a browser without BroadcastChannel still works, for its own tab', () => {
  vi.stubGlobal('BroadcastChannel', undefined)
  expect(() => tab().tellLogout()).not.toThrow()
})
