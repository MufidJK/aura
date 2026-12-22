import type { LucideIcon } from 'lucide-react'
import type { ReactNode } from 'react'

/** Something is broken: what happened, then what to do or what is still known. */
export function Banner({ icon: Icon, title, children }: { icon: LucideIcon; title: string; children?: ReactNode }) {
  return (
    <div className="flex gap-3 rounded-control bg-danger-surface px-4 py-3 text-danger">
      <Icon aria-hidden="true" className="size-5 shrink-0" />
      <div className="min-w-0">
        <p className="font-bold">{title}</p>
        {children !== undefined && <p className="mt-0.5">{children}</p>}
      </div>
    </div>
  )
}
