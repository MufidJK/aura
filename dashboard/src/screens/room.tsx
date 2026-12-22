import { cn } from 'cn'
import { CircleDashed, Unplug, Wifi, WifiOff } from 'lucide-react'
import { AcPanel } from '@/components/ac-panel.tsx'
import { Banner } from '@/components/banner.tsx'
import { EventList } from '@/components/event-list.tsx'
import { PageTitle } from '@/components/page-title.tsx'
import { PresencePanel } from '@/components/presence-panel.tsx'
import { ReadingsPanel } from '@/components/readings.tsx'
import { Button } from '@/components/ui/button.tsx'
import type { DeviceState } from '@/device/reduce.ts'
import {
  acView,
  compressorWaitSeconds,
  deviceOnline,
  FRESH_MS,
  lastDataAt,
  presenceView,
  readings,
  telemetryFreshness,
} from '@/device/selectors.ts'
import type { RoomConnection } from '@/session/session.ts'
import { formatMoment } from '@/text/format.ts'
import { text } from '@/text/id.ts'

interface RoomScreenProps {
  deviceId: string
  connection: RoomConnection
  connectedAt: number | null
  device: DeviceState
  now: number
  onLogout: () => void
}

type Status = 'online' | 'offline' | 'checking' | 'disconnected'

const STATUS_LOOK = {
  online: { icon: Wifi, color: 'text-primary' },
  offline: { icon: WifiOff, color: 'text-danger' },
  disconnected: { icon: Unplug, color: 'text-danger' },
  checking: { icon: CircleDashed, color: 'text-muted-foreground' },
}

function statusOf(connection: RoomConnection, online: boolean | null): Status {
  if (connection === 'reconnecting' || connection === 'unreachable') return 'disconnected'
  if (connection === 'connecting' || online === null) return 'checking'
  return online ? 'online' : 'offline'
}

export function RoomScreen({ deviceId, connection, connectedAt, device, now, onLogout }: RoomScreenProps) {
  const status = statusOf(connection, deviceOnline(device))
  const freshness = telemetryFreshness(device, now, connection === 'connected')
  const lastData = lastDataAt(device)
  const lastDataText = lastData === null ? null : text.readings.lastData(formatMoment(lastData, now))
  const { icon: StatusIcon, color } = STATUS_LOOK[status]

  // A banner already explains why there is no data, or gives the time of the last data.
  let note: string | null = null
  if (freshness === 'stale' && status !== 'offline') note = lastDataText
  if (freshness === 'waiting' && (status === 'online' || status === 'checking')) {
    const tooLong = connectedAt !== null && now - connectedAt > FRESH_MS
    note = tooLong ? text.readings.waitingTooLong : text.readings.waiting
  }

  return (
    <div className="page-padding mx-auto w-full max-w-[1120px]">
      <header className="flex items-center justify-between gap-3">
        <div className="flex min-w-0 flex-wrap items-baseline gap-x-2">
          <PageTitle className="text-lg font-bold" />
          <span className="min-w-0 break-words text-muted-foreground">{deviceId}</span>
        </div>
        <div className="flex shrink-0 items-center gap-3">
          <span className={cn('flex items-center gap-1.5 font-bold', color)}>
            <StatusIcon aria-hidden="true" className="size-5 shrink-0" />
            {text.header[status]}
          </span>
          <Button variant="quiet" size="small" onClick={onLogout}>
            {text.header.logout}
          </Button>
        </div>
      </header>

      <p role="status" className="sr-only">
        {status === 'checking' ? '' : text.announce[status]}
      </p>

      <main className="mt-4 border-t border-border pt-5">
        {connection === 'reconnecting' && <Banner icon={Unplug} title={text.banner.reconnecting} />}
        {connection === 'unreachable' && (
          <Banner icon={Unplug} title={text.banner.unreachable}>
            {text.banner.unreachableHelp}
          </Banner>
        )}
        {status === 'offline' && (
          <Banner icon={WifiOff} title={text.banner.offline}>
            {lastDataText ?? text.banner.noData}
          </Banner>
        )}

        <div className="mt-5 grid gap-6 first:mt-0 wide:grid-cols-[3fr_2fr] wide:grid-rows-[auto_1fr] wide:gap-x-14">
          <ReadingsPanel readings={readings(device)} live={freshness !== 'stale'} note={note} />
          <AcPanel
            ac={acView(device)}
            waitSeconds={compressorWaitSeconds(device, now)}
            live={status === 'online'}
            now={now}
          />
          <PresencePanel presence={presenceView(device)} live={freshness !== 'stale'} />
          <EventList events={device.events} now={now} />
        </div>
      </main>
    </div>
  )
}
