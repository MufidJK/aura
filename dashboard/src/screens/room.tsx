import { AcPanel } from '@/components/ac-panel.tsx'
import { EventList } from '@/components/event-list.tsx'
import { PresencePanel } from '@/components/presence-panel.tsx'
import { ReadingsPanel } from '@/components/readings.tsx'
import type { Power } from '@/contract/outgoing.ts'
import type { AcCommand } from '@/device/control.ts'
import type { DeviceState } from '@/device/reduce.ts'
import { FRESH_MS, lastDataAt, presenceView, readings, telemetryFreshness } from '@/device/selectors.ts'
import type { Status } from '@/device/status.ts'
import { coolingView } from '@/forecast/view.ts'
import { formatMoment } from '@/text/format.ts'
import { text } from '@/text/text.ts'

interface RoomScreenProps {
  status: Status
  connected: boolean
  connectedAt: number | null
  device: DeviceState
  command: AcCommand | null
  now: number
  onAc: (power: Power) => void
}

export function RoomScreen({ status, connected, connectedAt, device, command, now, onAc }: RoomScreenProps) {
  const freshness = telemetryFreshness(device, now, connected)
  const lastData = lastDataAt(device)

  // A banner already explains why there is no data, or gives the time of the last data.
  let note: string | null = null
  if (freshness === 'stale' && status !== 'offline' && lastData !== null) {
    note = text.readings.lastData(formatMoment(lastData, now))
  }
  if (freshness === 'waiting' && (status === 'online' || status === 'checking')) {
    const tooLong = connectedAt !== null && now - connectedAt > FRESH_MS
    note = tooLong ? text.readings.waitingTooLong : text.readings.waiting
  }

  return (
    <div className="grid gap-6 wide:grid-cols-[3fr_2fr] wide:grid-rows-[auto_1fr] wide:gap-x-14">
      <ReadingsPanel
        readings={readings(device)}
        cooling={coolingView(device, now, connected)}
        live={freshness !== 'stale'}
        note={note}
      />
      <AcPanel
        device={device}
        command={command}
        connected={connected}
        live={status === 'online'}
        now={now}
        onAc={onAc}
      />
      <PresencePanel presence={presenceView(device, status === 'disconnected')} live={freshness !== 'stale'} />
      <EventList events={device.events} now={now} />
    </div>
  )
}
