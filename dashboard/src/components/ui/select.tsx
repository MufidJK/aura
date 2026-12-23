import { cn } from 'cn'
import { ChevronDown } from 'lucide-react'
import * as React from 'react'

/**
 * The select of the browser, so a phone shows its own list. When `locked` it stays in the tab
 * order (`disabled` would remove it), but the list does not open and the value does not change.
 */
function Select({ className, locked, onKeyDown, ...props }: React.ComponentProps<'select'> & { locked: boolean }) {
  return (
    <div className={cn('relative', locked && 'cursor-not-allowed', className)}>
      <select
        data-slot="select"
        aria-disabled={locked || undefined}
        onKeyDown={(event) => {
          if (locked && event.key !== 'Tab') event.preventDefault()
          onKeyDown?.(event)
        }}
        className="min-h-12 w-full appearance-none rounded-control border-2 border-control bg-surface pr-11 pl-3.5 text-base text-foreground not-aria-disabled:hover:border-foreground aria-disabled:pointer-events-none aria-disabled:border-dashed aria-disabled:bg-transparent aria-disabled:text-muted-foreground"
        {...props}
      />
      <ChevronDown
        aria-hidden="true"
        className="pointer-events-none absolute top-1/2 right-3.5 size-5 -translate-y-1/2 text-muted-foreground"
      />
    </div>
  )
}

export { Select }
