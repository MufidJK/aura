/** Whether somebody can see this tab of the browser. */
export interface Visibility {
  isVisible(): boolean
  /** Returns a function that ends the listening. */
  onChange(listener: () => void): () => void
}

type Page = Pick<EventTarget, 'addEventListener' | 'removeEventListener'> & { visibilityState: string }

export function createVisibility(): Visibility {
  // The types of the tests know only Node, which has no `document`.
  const { document: page } = globalThis as unknown as { document: Page }
  return {
    isVisible: () => page.visibilityState === 'visible',
    onChange(listener) {
      page.addEventListener('visibilitychange', listener)
      return () => page.removeEventListener('visibilitychange', listener)
    },
  }
}
