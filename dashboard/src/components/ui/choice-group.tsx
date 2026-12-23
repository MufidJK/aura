import { cn } from 'cn'
import { RadioGroup } from 'radix-ui'
import * as React from 'react'

/** A radio group that looks like buttons of the same width. */
function ChoiceGroup({ className, ...props }: React.ComponentProps<typeof RadioGroup.Root>) {
  return <RadioGroup.Root data-slot="choice-group" className={cn('grid grid-cols-3 gap-2', className)} {...props} />
}

// The chosen one has a thicker outline and bold text, so it is not shown by color alone.
function Choice({ className, ...props }: React.ComponentProps<typeof RadioGroup.Item>) {
  return (
    <RadioGroup.Item
      data-slot="choice"
      className={cn(
        'min-h-12 min-w-0 rounded-control bg-transparent px-1.5 text-sm leading-tight text-foreground inset-ring inset-ring-control hover:inset-ring-foreground active:bg-surface aria-checked:font-bold aria-checked:inset-ring-2 aria-checked:inset-ring-primary',
        className,
      )}
      {...props}
    />
  )
}

export { Choice, ChoiceGroup }
