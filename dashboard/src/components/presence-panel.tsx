import { cn } from 'cn'
import type { PresenceView } from '@/device/selectors.ts'
import { formatDistance } from '@/text/format.ts'
import { text } from '@/text/id.ts'
import { SensorError } from './readings.tsx'

const LINE_CM = 600
const METRES = [0, 1, 2, 3, 4, 5, 6]

const percent = (centimetres: number) => `${(Math.min(centimetres, LINE_CM) / LINE_CM) * 100}%`

/** The room as the radar sees it. Hidden from screen readers: the sentence above says the same. */
function DistanceLine({ distanceCm, live }: { distanceCm: number; live: boolean }) {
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
        <div
          data-slot="dot"
          className={cn(
            'absolute top-1/2 size-4 -translate-1/2 rounded-full motion-safe:transition-[left] motion-safe:duration-150',
            live ? 'bg-primary' : 'bg-muted-foreground',
          )}
          style={{ left: percent(distanceCm) }}
        />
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

export function PresencePanel({ presence, live }: { presence: PresenceView; live: boolean }) {
  const occupied = presence.kind === 'occupied' ? presence : null
  const distance = occupied?.distanceCm ?? null
  const details = [
    occupied?.movement ? text.presence[occupied.movement] : null,
    distance === null ? null : text.presence.fromDevice(formatDistance(distance)),
  ].filter((part) => part !== null)

  return (
    <section
      aria-labelledby="presence"
      className={cn('border-t border-border pt-5', !live && 'text-muted-foreground')}
    >
      <h2 id="presence" className="text-lg font-bold">
        {text.presence[presence.kind]}
      </h2>
      {details.length > 0 && <p className="mt-0.5">{details.join(', ')}</p>}
      {presence.kind !== 'waiting' && !presence.radarOk && <SensorError className="mt-1" />}
      {distance !== null && <DistanceLine distanceCm={distance} live={live} />}
    </section>
  )
}
