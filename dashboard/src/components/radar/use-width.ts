import { useLayoutEffect, useState, type RefObject } from 'react'

/** Only until the element is measured, and in tests without a layout. */
const DEFAULT_WIDTH = 340

/** The width of the element, measured before the first paint so that nothing jumps. */
export function useWidth(ref: RefObject<Element | null>): number {
  const [width, setWidth] = useState(DEFAULT_WIDTH)
  useLayoutEffect(() => {
    const element = ref.current
    if (element === null) return
    const measure = () => setWidth(element.getBoundingClientRect().width || DEFAULT_WIDTH)
    measure()
    const observer = new ResizeObserver(measure)
    observer.observe(element)
    return () => observer.disconnect()
  }, [ref])
  return width
}
