import { cn } from 'cn'
import type { PresenceView } from '@/device/selectors.ts'
import { formatDistance } from '@/text/format.ts'
import { text } from '@/text/text.ts'
import { DistanceLine } from './distance-line.tsx'
import { SensorError } from './readings.tsx'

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
