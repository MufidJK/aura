import { cn } from 'cn'
import { House, MessageCircle, Radar, Settings } from 'lucide-react'
import { PAGE_HASH, type Page } from '@/navigation.ts'
import { text } from '@/text/text.ts'

const ITEMS: { page: Page; icon: typeof House }[] = [
  { page: 'room', icon: House },
  { page: 'ask', icon: MessageCircle },
  { page: 'radar', icon: Radar },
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
          // Each column is as wide as its word needs: four equal ones do not fit at 320 px.
          <li key={target} className={cn(bottom && 'flex-auto')}>
            {/* The page you are on has a line and bold text, so it is not shown by color alone. */}
            <a
              href={PAGE_HASH[target]}
              aria-current={target === page ? 'page' : undefined}
              className={cn(
                'flex min-h-11 items-center justify-center border-transparent text-muted-foreground underline-offset-4 hover:underline active:text-foreground aria-[current=page]:border-primary aria-[current=page]:font-bold aria-[current=page]:text-primary',
                // Four words do not fit next to their icons at 320 px, so on a phone the icon is above.
                bottom ? 'h-full flex-col gap-0.5 border-t-3 px-1 leading-tight -outline-offset-3' : 'gap-2 border-b-3 px-3',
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
