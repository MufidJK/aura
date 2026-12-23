import { cva, type VariantProps } from 'class-variance-authority'
import { cn } from 'cn'
import * as React from 'react'

// Hover adds an underline and pressed an outline, so no state is shown by color alone.
const buttonVariants = cva(
  'inline-flex items-center justify-center rounded-control border-2 font-[650] whitespace-nowrap underline-offset-4 select-none hover:underline motion-safe:transition-colors motion-safe:duration-150 aria-disabled:border-dashed aria-disabled:border-control aria-disabled:bg-transparent aria-disabled:text-muted-foreground aria-disabled:no-underline',
  {
    variants: {
      variant: {
        primary: 'border-primary bg-primary text-on-primary active:border-foreground',
        quiet: 'border-control bg-transparent text-foreground active:border-foreground',
      },
      size: {
        large: 'min-h-13 w-full px-5 text-base',
        small: 'min-h-11 px-3.5 text-sm',
      },
    },
    defaultVariants: { variant: 'primary', size: 'large' },
  },
)

function Button({
  className,
  variant,
  size,
  type = 'button',
  ...props
}: React.ComponentProps<'button'> & VariantProps<typeof buttonVariants>) {
  return (
    <button
      data-slot="button"
      type={type}
      className={cn(buttonVariants({ variant, size, className }))}
      {...props}
    />
  )
}

export { Button }
