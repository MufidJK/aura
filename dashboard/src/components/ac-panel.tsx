import { cn } from 'cn'
import { Clock, Power, PowerOff } from 'lucide-react'
import type { AcView } from '@/device/selectors.ts'
import { formatCountdown, formatMoment } from '@/text/format.ts'
import { acChangeText, text } from '@/text/id.ts'

interface AcPanelProps {
  ac: AcView
  waitSeconds: number
  live: boolean
  now: number
}

function changeLine(ac: AcView, now: number): string | null {
  if (ac.kind === 'waiting' || ac.power === 'unknown' || ac.source === null) return null
  const change = acChangeText(ac.power, ac.source)
  if (ac.changed === null) return change
  const time = formatMoment(ac.changed.at, now)
  return `${change}, ${ac.changed.exact ? time : text.ac.before(time)}`
}

/** Shows the AC. Control comes in part 2, so there is no button and no place held for one. */
export function AcPanel({ ac, waitSeconds, live, now }: AcPanelProps) {
  const power = ac.kind === 'known' ? ac.power : null
  const change = changeLine(ac, now)
  const known = power === 'on' || power === 'off'
  const Icon = power === 'on' ? Power : PowerOff
  return (
    <section
      aria-labelledby="ac"
      className={cn('self-start rounded-panel bg-surface p-5', !live && 'text-muted-foreground')}
    >
      <h2 id="ac" className="flex items-center gap-2.5 text-xl font-bold">
        {known && (
          <Icon aria-hidden="true" className={cn('size-5 shrink-0', live && power === 'on' && 'text-primary')} />
        )}
        {text.ac[power ?? 'waiting']}
      </h2>
      {change && <p className="mt-1.5">{change}</p>}
      {known && !live && <p className="mt-1.5 text-muted-foreground">{text.ac.lastKnown}</p>}
      {known && live && ac.kind === 'known' && !ac.confirmed && (
        <p className="mt-1.5 text-muted-foreground">{text.ac.notConfirmed}</p>
      )}
      {waitSeconds > 0 && (
        <div className="mt-4">
          <p className="flex items-center gap-2 text-base font-[650] text-warning">
            <Clock aria-hidden="true" className="size-5 shrink-0" />
            {text.ac.wait(formatCountdown(waitSeconds))}
          </p>
          <p className="mt-1 text-muted-foreground">{text.ac.waitReason}</p>
        </div>
      )}
    </section>
  )
}
