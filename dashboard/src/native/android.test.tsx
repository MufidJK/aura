import { App } from '@capacitor/app'
import { SystemBars } from '@capacitor/core'
import { afterEach, beforeEach, expect, test, vi } from 'vitest'
import { applyTheme } from '@/theme.ts'
import { startAndroid } from './android.ts'

vi.mock('@capacitor/app', () => ({ App: { addListener: vi.fn(), minimizeApp: vi.fn() } }))
vi.mock('@capacitor/core', () => ({
  SystemBars: { setStyle: vi.fn() },
  SystemBarsStyle: { Dark: 'DARK', Light: 'LIGHT', Default: 'DEFAULT' },
}))

const lastStyle = () => vi.mocked(SystemBars.setStyle).mock.lastCall?.[0].style

beforeEach(() => vi.clearAllMocks())
afterEach(() => applyTheme('system'))

test('the icons in the bars of Android follow the theme of the app', async () => {
  applyTheme('dark')
  startAndroid(() => true)
  expect(lastStyle()).toBe('DARK')

  applyTheme('light')
  await vi.waitFor(() => expect(lastStyle()).toBe('LIGHT'))

  applyTheme('system')
  await vi.waitFor(() => expect(lastStyle()).toBe('DEFAULT'))
})

test('"back" goes to the page before, and leaves the app on the first page', () => {
  const back = vi.spyOn(window.history, 'back').mockImplementation(() => {})
  startAndroid(() => true)
  const [event, press] = vi.mocked(App.addListener).mock.lastCall as unknown as [
    string,
    (state: { canGoBack: boolean }) => void,
  ]
  expect(event).toBe('backButton')

  press({ canGoBack: true })
  expect(back).toHaveBeenCalledOnce()
  expect(App.minimizeApp).not.toHaveBeenCalled()

  press({ canGoBack: false })
  expect(back).toHaveBeenCalledOnce()
  expect(App.minimizeApp).toHaveBeenCalledOnce()
})

test('"back" on the login page leaves the app, also when there are pages before it', () => {
  const back = vi.spyOn(window.history, 'back').mockImplementation(() => {})
  back.mockClear()
  startAndroid(() => false)
  const press = vi.mocked(App.addListener).mock.lastCall?.[1] as unknown as (state: { canGoBack: boolean }) => void

  press({ canGoBack: true })
  expect(back).not.toHaveBeenCalled()
  expect(App.minimizeApp).toHaveBeenCalledOnce()
})
