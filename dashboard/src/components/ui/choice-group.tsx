import { cn } from 'cn'
import type { LucideIcon } from 'lucide-react'
import { RadioGroup } from 'radix-ui'
import * as React from 'react'

/** A radio group that looks like buttons of the same size. */
function ChoiceGroup({ className, ...props }: React.ComponentProps<typeof RadioGroup.Root>) {
  return <RadioGroup.Root data-slot="choice-group" className={cn('@container grid grid-cols-3 gap-2', className)} {...props} />
}

// The chosen one has a thicker outline and bold text, so it is not shown by color alone.
function Choice({ className, icon: Icon, children, ...props }: React.ComponentProps<typeof RadioGroup.Item> & { icon?: LucideIcon }) {
  return (
    <RadioGroup.Item
      data-slot="choice"
      className={cn(
        'group flex min-h-12 min-w-0 flex-col items-center justify-center gap-1 rounded-control bg-transparent px-1.5 py-2 text-sm leading-tight text-foreground inset-ring inset-ring-control hover:inset-ring-foreground active:bg-surface aria-checked:font-bold aria-checked:inset-ring-2 aria-checked:inset-ring-primary',
        className,
      )}
      {...props}
    >
      {Icon === undefined ? (
        <span>{children}</span>
      ) : (
        <>
          <Icon aria-hidden="true" className="size-5 shrink-0 group-aria-checked:text-primary" />
          {/*
           * The width of the group decides about a second line, not the bold text, so a choice moves nothing.
           * Room for two lines in every button keeps the icons at the same height.
           */}
          <span className="flex min-h-[2lh] w-min items-center @sm:min-h-0 @sm:w-auto @sm:whitespace-nowrap">{children}</span>
        </>
      )}
    </RadioGroup.Item>
  )
}

export { Choice, ChoiceGroup }
