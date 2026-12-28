import { cn } from 'cn'
import { CircleDashed, Unplug, Wifi, WifiOff } from 'lucide-react'
import { useSyncExternalStore } from 'react'
import type { Chat } from '@/ask/chat.ts'
import { Banner } from '@/components/banner.tsx'
import { Navigation } from '@/components/navigation.tsx'
import { PageTitle } from '@/components/page-title.tsx'
import type { Power } from '@/contract/outgoing.ts'
import type { AcCommand } from '@/device/control.ts'
import type { DeviceState } from '@/device/reduce.ts'
import { deviceOnline, lastDataAt } from '@/device/selectors.ts'
import type { SettingChoice, SettingsChange } from '@/device/settings.ts'
import { statusOf } from '@/device/status.ts'
import type { Page } from '@/navigation.ts'
import type { RadarSource } from '@/radar/types.ts'
import type { RoomConnection } from '@/session/session.ts'
import { formatMoment } from '@/text/format.ts'
import type { Language } from '@/text/language.ts'
import { acAnswerText, settingsOutcomeText, text, updateAnnouncement } from '@/text/text.ts'
import type { Theme } from '@/theme.ts'
import type { UpdateRequest } from '@/update/request.ts'
import { AskScreen } from './ask.tsx'
import { RadarScreen } from './radar.tsx'
import { RoomScreen } from './room.tsx'
import { SettingsScreen } from './settings.tsx'

export interface SignedInScreenProps {
  page: Page
  deviceId: string
  email: string
  connection: RoomConnection
  connectedAt: number | null
  device: DeviceState
  command: AcCommand | null
  settings: SettingsChange | null
  updateRequest: UpdateRequest | null
  radar: RadarSource
  /** The chat of the page Tanya, which lives longer than the page. */
  chat: Chat
  /** The device does not know live radar data. */
  radarRefused: boolean
  theme: Theme
  language: Language
  now: number
  onAc: (power: Power) => void
  onSetting: (choice: SettingChoice) => void
  onUpdate: (version: string, password: string) => void
  onTheme: (theme: Theme) => void
  onLanguage: (language: Language) => void
  onLogout: () => void
}

const STATUS_LOOK = {
  online: { icon: Wifi, color: 'text-primary' },
  offline: { icon: WifiOff, color: 'text-danger' },
  disconnected: { icon: Unplug, color: 'text-danger' },
  checking: { icon: CircleDashed, color: 'text-muted-foreground' },
}

/** What all pages share: the name, the status, the navigation, the banners, the live region. */
export function SignedInScreen(props: SignedInScreenProps) {
  const { page, deviceId, email, connection, connectedAt, device, command, settings, theme, now } = props
  const status = statusOf(connection, deviceOnline(device))
  const connected = connection === 'connected'
  const lastData = lastDataAt(device)
  const { icon: StatusIcon, color } = STATUS_LOOK[status]
  const nameLook = 'text-lg font-bold'
  const { said } = useSyncExternalStore(props.chat.subscribe, props.chat.getSnapshot)

  return (
    <>
      <div className="page-padding above-bottom-bar mx-auto w-full max-w-[1120px]">
        <header className="flex items-center justify-between gap-x-8 gap-y-3">
          <div className="flex min-w-0 flex-wrap items-baseline gap-x-2">
            {page === 'room' ? (
              <PageTitle className={nameLook}>{text.appName}</PageTitle>
            ) : (
              <span className={nameLook}>{text.appName}</span>
            )}
            <span className="min-w-0 wrap-break-word text-muted-foreground">{deviceId}</span>
          </div>
          <Navigation page={page} place="header" />
          <span className={cn('flex min-h-11 shrink-0 items-center gap-1.5 font-bold wide:ml-auto', color)}>
            <StatusIcon aria-hidden="true" className="size-5 shrink-0" />
            {text.header[status]}
          </span>
        </header>

        {/* The only live region. A new line is read alone, and a countdown is not read at all. */}
        <div role="status" aria-atomic="false" className="sr-only">
          <p>{status === 'checking' ? '' : text.announce[status]}</p>
          <p>{acAnswerText(command, now, 0)}</p>
          <p>{settingsOutcomeText(settings, now)}</p>
          <p>{updateAnnouncement(props.updateRequest, device.update)}</p>
          {/* A new element for each, so also the same words are read again. */}
          <p>{said && <span key={said.id}>{said.text}</span>}</p>
        </div>

        <main className="mt-2 border-t border-border pt-5">
          {connection === 'reconnecting' && <Banner icon={Unplug} title={text.banner.reconnecting} />}
          {connection === 'unreachable' && (
            <Banner icon={Unplug} title={text.banner.unreachable}>
              {text.banner.unreachableHelp}
            </Banner>
          )}
          {status === 'offline' && (
            <Banner icon={WifiOff} title={text.banner.offline}>
              {lastData === null ? text.banner.noData : text.readings.lastData(formatMoment(lastData, now))}
            </Banner>
          )}
          <div className="mt-5 first:mt-0">
            {page === 'ask' && <AskScreen chat={props.chat} device={device} connected={connected} now={now} />}
            {page === 'radar' && (
              <RadarScreen
                source={props.radar}
                connected={connected}
                online={deviceOnline(device)}
                onlineSince={device.onlineSince}
                setup={device.radarSetup}
                refused={props.radarRefused}
              />
            )}
            {page === 'room' && (
              <RoomScreen
                status={status}
                connected={connected}
                connectedAt={connectedAt}
                device={device}
                command={command}
                now={now}
                onAc={props.onAc}
              />
            )}
            {page === 'settings' && (
              <SettingsScreen
                deviceId={deviceId}
                email={email}
                device={device}
                connected={connected}
                change={settings}
                updateRequest={props.updateRequest}
                theme={theme}
                language={props.language}
                now={now}
                onSetting={props.onSetting}
                onUpdate={props.onUpdate}
                onTheme={props.onTheme}
                onLanguage={props.onLanguage}
                onLogout={props.onLogout}
              />
            )}
          </div>
        </main>
      </div>
      <Navigation page={page} place="bottom" />
    </>
  )
}
