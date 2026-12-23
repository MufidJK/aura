import { cn } from 'cn'
import { Label as LabelPrimitive } from 'radix-ui'
import * as React from 'react'

function Label({ className, ...props }: React.ComponentProps<typeof LabelPrimitive.Root>) {
  return <LabelPrimitive.Root data-slot="label" className={cn('select-none', className)} {...props} />
}

export { Label }
