import { useEffect, useRef } from 'react'
import { text } from '@/text/id.ts'

/**
 * The name, set in type. It takes the focus when its screen opens, so the keyboard and a screen
 * reader start at the top of the new screen and not at a button that is gone.
 */
export function PageTitle({ className }: { className?: string }) {
  const title = useRef<HTMLHeadingElement>(null)
  useEffect(() => title.current?.focus(), [])
  return (
    <h1 ref={title} tabIndex={-1} className={className}>
      {text.appName}
    </h1>
  )
}
