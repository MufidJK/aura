import { cn } from 'cn'
import { House, Settings } from 'lucide-react'
import { PAGE_HASH, type Page } from '@/navigation.ts'
import { text } from '@/text/id.ts'

const ITEMS: { page: Page; icon: typeof House }[] = [
  { page: 'room', icon: House },
  { page: 'settings', icon: Settings },
]

/** At the bottom of a phone, in the header of a laptop. The CSS shows one of the two. */
export function Navigation({ page, place }: { page: Page; place: 'bottom' | 'header' }) {
  const bottom = place === 'bottom'
  return (
    <nav
      aria-label={text.nav.label}
      className={
        bottom
          ? 'bottom-bar fixed inset-x-0 bottom-0 border-t border-border bg-background wide:hidden'
          : 'hidden wide:block'
      }
    >
      <ul className={cn('flex', bottom ? 'h-full' : 'gap-2')}>
        {ITEMS.map(({ page: target, icon: Icon }) => (
          <li key={target} className={cn(bottom && 'flex-1')}>
            {/* The page you are on has a line and bold text, so it is not shown by color alone. */}
            <a
              href={PAGE_HASH[target]}
              aria-current={target === page ? 'page' : undefined}
              className={cn(
                'flex min-h-11 items-center justify-center gap-2 border-transparent px-3 text-muted-foreground underline-offset-4 hover:underline active:text-foreground aria-[current=page]:border-primary aria-[current=page]:font-bold aria-[current=page]:text-primary',
                bottom ? 'h-full border-t-3 -outline-offset-3' : 'border-b-3',
              )}
            >
              <Icon aria-hidden="true" className="size-5 shrink-0" />
              {text.nav[target]}
            </a>
          </li>
        ))}
      </ul>
    </nav>
  )
}
