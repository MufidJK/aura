import { useEffect, useRef, type ReactNode } from 'react'

/**
 * It takes the focus when its page opens, so the keyboard and a screen reader start at the top of
 * the new page and not at a control that is gone.
 */
export function PageTitle({ className, children }: { className?: string; children: ReactNode }) {
  const title = useRef<HTMLHeadingElement>(null)
  useEffect(() => {
    document.documentElement.scrollTop = 0
    title.current?.focus({ preventScroll: true })
  }, [])
  return (
    <h1 ref={title} tabIndex={-1} className={className}>
      {children}
    </h1>
  )
}
