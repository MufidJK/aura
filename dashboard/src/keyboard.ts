/*
 * No browser says that the keyboard of a phone is open. So it is taken as open when a text field has
 * the focus and the window is much lower than it has been. While it is, the root element has
 * `data-keyboard`, and index.css takes the navigation bar away.
 */

/** Less than a keyboard, and more than an address bar that slides away. */
const KEYBOARD_PX = 150
/**
 * A tap on "Kirim" first moves the focus to the button. A bar that came back at that moment would move
 * the button away from under the finger, and the tap would be lost.
 */
const FOCUS_WAIT_MS = 300
const TEXT_TYPES = ['text', 'search', 'email', 'url', 'tel', 'password', 'number']

const takesText = (element: Element | null) =>
  element instanceof HTMLTextAreaElement || (element instanceof HTMLInputElement && TEXT_TYPES.includes(element.type))

/** Returns a function that stops the watching. */
export function watchKeyboard(): () => void {
  const root = document.documentElement
  let width = window.innerWidth
  let highest = window.innerHeight
  let wait: number | undefined

  const decide = () => {
    // Another width is a turned phone, or another window: what was high before says nothing now.
    if (window.innerWidth !== width) {
      width = window.innerWidth
      highest = window.innerHeight
    }
    highest = Math.max(highest, window.innerHeight)
    const open = takesText(document.activeElement) && highest - window.innerHeight >= KEYBOARD_PX
    root.toggleAttribute('data-keyboard', open)
  }

  const decideLater = () => {
    window.clearTimeout(wait)
    wait = window.setTimeout(decide, FOCUS_WAIT_MS)
  }

  window.addEventListener('resize', decide)
  document.addEventListener('focusin', decideLater)
  document.addEventListener('focusout', decideLater)
  return () => {
    window.clearTimeout(wait)
    window.removeEventListener('resize', decide)
    document.removeEventListener('focusin', decideLater)
    document.removeEventListener('focusout', decideLater)
    root.removeAttribute('data-keyboard')
  }
}
