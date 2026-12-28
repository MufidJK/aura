import type { DeviceEvent } from '@/device/reduce.ts'
import { formatMoment } from '@/text/format.ts'
import { eventText, text } from '@/text/text.ts'

export function EventList({ events, now }: { events: DeviceEvent[]; now: number }) {
  return (
    <section aria-labelledby="events" className="border-t border-border pt-5">
      <h2 id="events" className="text-lg font-bold">
        {text.events.title}
      </h2>
      {events.length === 0 ? (
        <p className="mt-1.5 text-muted-foreground">{text.events.empty}</p>
      ) : (
        <ol className="mt-1.5">
          {events.map((event) => (
            <li key={event.key} className="flex gap-4 py-1.5">
              <time dateTime={new Date(event.at).toISOString()} className="shrink-0 text-muted-foreground">
                {formatMoment(event.at, now)}
              </time>
              <span className="min-w-0">{eventText(event.type, event.detail)}</span>
            </li>
          ))}
        </ol>
      )}
    </section>
  )
}
