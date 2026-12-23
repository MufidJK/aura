import { cn } from 'cn'
import * as React from 'react'

// 16 px text, so that iPhones do not zoom in when the field gets the focus.
function Input({ className, ...props }: React.ComponentProps<'input'>) {
  return (
    <input
      data-slot="input"
      className={cn(
        'min-h-12 w-full min-w-0 rounded-control border-2 border-control bg-surface px-3.5 text-base text-foreground hover:border-foreground aria-invalid:border-danger',
        className,
      )}
      {...props}
    />
  )
}

export { Input }
