import { afterEach, beforeEach, expect, test, vi } from 'vitest'
import { watchKeyboard } from './keyboard.ts'

const FULL = 844
const WITH_KEYBOARD = 500

function size(height: number, width = 390) {
  vi.stubGlobal('innerHeight', height)
  vi.stubGlobal('innerWidth', width)
}
function resize(height: number, width?: number) {
  size(height, width)
  window.dispatchEvent(new Event('resize'))
}
const isOpen = () => document.documentElement.hasAttribute('data-keyboard')
const focus = (id: string) => document.getElementById(id)!.focus()
const blur = () => (document.activeElement as HTMLElement).blur()

let stop: () => void

beforeEach(() => {
  vi.useFakeTimers()
  document.body.innerHTML = `
    <input id="question">
    <input id="email" type="email">
    <input id="password" type="password">
    <textarea id="note"></textarea>
    <input id="check" type="checkbox">
    <select id="list"><option>1</option></select>
    <button id="send">Kirim</button>`
  size(FULL)
  stop = watchKeyboard()
})

afterEach(() => {
  stop()
  vi.useRealTimers()
  vi.unstubAllGlobals()
})

test.each(['question', 'email', 'password', 'note'])('opens: %s has the focus and the window gets lower', (id) => {
  focus(id)
  expect(isOpen()).toBe(false)
  resize(WITH_KEYBOARD)
  expect(isOpen()).toBe(true)
})

// The back button of Android closes the keyboard and leaves the focus where it was.
test('closes when the window is high again, with the focus still in the field', () => {
  focus('question')
  resize(WITH_KEYBOARD)
  expect(isOpen()).toBe(true)
  resize(FULL)
  expect(isOpen()).toBe(false)
  expect(document.activeElement?.id).toBe('question')
})

test('150 px lower is a keyboard, and 100 px or 149 px lower is not', () => {
  focus('question')
  resize(FULL - 100)
  expect(isOpen()).toBe(false)
  resize(FULL - 149)
  expect(isOpen()).toBe(false)
  resize(FULL - 150)
  expect(isOpen()).toBe(true)
})

test('lower is counted from the highest window so far, not from the first one', () => {
  stop()
  size(FULL - 100)
  stop = watchKeyboard()
  focus('question')
  resize(FULL)
  resize(FULL - 150)
  expect(isOpen()).toBe(true)
})

test('a lower window without a focus is not a keyboard', () => {
  resize(WITH_KEYBOARD)
  expect(isOpen()).toBe(false)
  vi.advanceTimersByTime(300)
  expect(isOpen()).toBe(false)
})

test.each(['check', 'list', 'send'])('%s is not a text field', (id) => {
  focus(id)
  resize(WITH_KEYBOARD)
  vi.advanceTimersByTime(300)
  expect(isOpen()).toBe(false)
})

test('a turned phone starts again with the highest window', () => {
  focus('question')
  resize(390, 844)
  expect(isOpen()).toBe(false)
  resize(200, 844)
  expect(isOpen()).toBe(true)
  resize(390, 844)
  expect(isOpen()).toBe(false)
})

test('a new focus is decided 300 ms later, never at once', () => {
  resize(WITH_KEYBOARD)
  focus('question')
  expect(isOpen()).toBe(false)
  vi.advanceTimersByTime(299)
  expect(isOpen()).toBe(false)
  vi.advanceTimersByTime(1)
  expect(isOpen()).toBe(true)
})

// A tap on "Kirim". A bar that comes back at that moment moves the button away under the finger.
test.each([
  ['moves to a button', () => focus('send')],
  ['leaves the field', blur],
])('a focus that %s changes nothing before 300 ms', (_what, move) => {
  focus('question')
  resize(WITH_KEYBOARD)
  move()
  expect(isOpen()).toBe(true)
  vi.advanceTimersByTime(299)
  expect(isOpen()).toBe(true)
  vi.advanceTimersByTime(1)
  expect(isOpen()).toBe(false)
})

test('the 300 ms start again with every change of the focus', () => {
  focus('question')
  resize(WITH_KEYBOARD)
  focus('password')
  vi.advanceTimersByTime(299)
  focus('send')
  vi.advanceTimersByTime(299)
  expect(isOpen()).toBe(true)
  vi.advanceTimersByTime(1)
  expect(isOpen()).toBe(false)
})

test('the stop function takes the attribute away and ends the watching', () => {
  focus('question')
  resize(WITH_KEYBOARD)
  expect(isOpen()).toBe(true)
  stop()
  expect(isOpen()).toBe(false)
  resize(WITH_KEYBOARD)
  focus('password')
  vi.advanceTimersByTime(300)
  expect(isOpen()).toBe(false)
})

test('the stop function also ends a wait that has started', () => {
  resize(WITH_KEYBOARD)
  focus('question')
  stop()
  vi.advanceTimersByTime(300)
  expect(isOpen()).toBe(false)
})
