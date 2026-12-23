import { cn } from 'cn'
import { Switch as SwitchPrimitive } from 'radix-ui'
import * as React from 'react'

// 52 x 32 px. The invisible ::after makes the area to touch 44 px high. The place of the thumb
// shows on and off, and a dashed outline shows that it is locked, so neither needs color.
function Switch({ className, ...props }: React.ComponentProps<typeof SwitchPrimitive.Root>) {
  return (
    <SwitchPrimitive.Root
      data-slot="switch"
      className={cn(
        'group relative flex h-8 w-13 shrink-0 items-center rounded-full border-2 border-control bg-surface px-1 after:absolute after:-inset-2 aria-disabled:border-dashed aria-disabled:bg-transparent not-aria-disabled:hover:border-foreground not-aria-disabled:data-[state=checked]:border-primary not-aria-disabled:data-[state=checked]:bg-primary',
        className,
      )}
      {...props}
    >
      <SwitchPrimitive.Thumb
        data-slot="switch-thumb"
        className="size-5 rounded-full bg-control data-[state=checked]:translate-x-5 group-not-aria-disabled:data-[state=checked]:bg-on-primary motion-safe:transition-transform motion-safe:duration-150"
      />
    </SwitchPrimitive.Root>
  )
}

export { Switch }
