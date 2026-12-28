import { cn } from 'cn'
import { text } from '@/text/text.ts'

const LINE_CM = 600
const METRES = [0, 1, 2, 3, 4, 5, 6]

const percent = (centimetres: number) => `${(Math.min(centimetres, LINE_CM) / LINE_CM) * 100}%`

/**
 * The room as the radar sees it. Without a distance there is no dot.
 * Hidden from screen readers: the text above it says the same.
 */
export function DistanceLine({ distanceCm, live }: { distanceCm: number | null; live: boolean }) {
  return (
    <div aria-hidden="true" data-slot="distance-line" className="mt-4 text-muted-foreground">
      <div className="relative mx-2 h-6">
        <div className="absolute inset-x-0 top-1/2 h-0.5 -translate-y-1/2 bg-control" />
        {METRES.map((metre) => (
          <div
            key={metre}
            className="absolute top-1/2 h-3 w-0.5 -translate-1/2 bg-control"
            style={{ left: percent(metre * 100) }}
          />
        ))}
        {distanceCm !== null && (
          <div
            data-slot="dot"
            className={cn(
              'absolute top-1/2 size-4 -translate-1/2 rounded-full motion-safe:transition-[left] motion-safe:duration-150',
              live ? 'bg-primary' : 'bg-muted-foreground',
            )}
            style={{ left: percent(distanceCm) }}
          />
        )}
      </div>
      <div className="relative mx-2 mt-1 h-5">
        <span className="absolute -left-2">{text.presence.device}</span>
        <span className="absolute left-1/3 -translate-x-1/2">2 m</span>
        <span className="absolute left-2/3 -translate-x-1/2">4 m</span>
        <span className="absolute -right-2">6 m</span>
      </div>
    </div>
  )
}
