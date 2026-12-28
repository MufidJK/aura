import { MonitorSmartphone, Moon, Sun } from 'lucide-react'
import { PageTitle } from '@/components/page-title.tsx'
import { Fact, Section } from '@/components/section.tsx'
import { UpdateSection } from '@/components/update-section.tsx'
import { Button } from '@/components/ui/button.tsx'
import { Choice, ChoiceGroup } from '@/components/ui/choice-group.tsx'
import { Select } from '@/components/ui/select.tsx'
import { Switch } from '@/components/ui/switch.tsx'
import type { CurrentConfig } from '@/contract/messages.ts'
import { isTimeoutAllowed } from '@/contract/outgoing.ts'
import type { DeviceState } from '@/device/reduce.ts'
import { lastDataAt } from '@/device/selectors.ts'
import {
  settingBlock,
  shownSettings,
  type SettingChoice,
  type SettingField,
  type SettingsChange,
} from '@/device/settings.ts'
import { formatMoment } from '@/text/format.ts'
import { LANGUAGES, LANGUAGE_NAMES, isLanguage, type Language } from '@/text/language.ts'
import { formatDuration, settingsStatusText, text } from '@/text/text.ts'
import { isTheme, THEMES, type Theme } from '@/theme.ts'
import type { UpdateRequest } from '@/update/request.ts'

const TIMEOUTS_S = [300, 600, 900, 1800, 3600, 7200]
const THEME_ICONS = { system: MonitorSmartphone, light: Sun, dark: Moon }

interface SwitchRowProps {
  id: string
  label: string
  help: string
  checked: boolean
  locked: boolean
  onChange: (checked: boolean) => void
}

function SwitchRow({ id, label, help, checked, locked, onChange }: SwitchRowProps) {
  return (
    <div className="flex items-center justify-between gap-4">
      <div className="min-w-0">
        <label htmlFor={id} className="block pt-1 text-base">
          {label}
        </label>
        <p id={`${id}-help`} className="pb-1 text-muted-foreground">
          {help}
        </p>
      </div>
      <Switch
        id={id}
        checked={checked}
        aria-describedby={`${id}-help`}
        aria-disabled={locked || undefined}
        onCheckedChange={(next) => {
          if (!locked) onChange(next)
        }}
      />
    </div>
  )
}

interface DeviceControlsProps {
  inUse: CurrentConfig
  change: SettingsChange | null
  isLocked: (field: SettingField) => boolean
  onSetting: (choice: SettingChoice) => void
}

function DeviceControls({ inUse, change, isLocked, onSetting }: DeviceControlsProps) {
  const words = text.settings.device
  const shown = shownSettings(change, inUse)
  // The device can have a time that the app does not offer, for example from its console.
  const times = [...new Set([...TIMEOUTS_S, shown.empty_timeout_s])].sort((a, b) => a - b)
  const outside = !isTimeoutAllowed(inUse.empty_timeout_s)
  return (
    <div className="mt-4 flex flex-col gap-5">
      <SwitchRow
        id="empty-off"
        label={words.emptyOff}
        help={words.emptyOffHelp}
        checked={shown.empty_off}
        locked={isLocked('empty_off')}
        onChange={(value) => onSetting({ field: 'empty_off', value })}
      />
      <div>
        <label htmlFor="empty-timeout" className="block text-base">
          {words.timeout}
        </label>
        <Select
          id="empty-timeout"
          className="mt-1.5"
          locked={isLocked('empty_timeout_s')}
          value={shown.empty_timeout_s}
          aria-describedby={outside ? 'empty-timeout-help' : undefined}
          onChange={(event) => {
            if (isLocked('empty_timeout_s')) return
            onSetting({ field: 'empty_timeout_s', value: Number(event.target.value) })
          }}
        >
          {times.map((seconds) => (
            <option key={seconds} value={seconds}>
              {formatDuration(seconds)}
            </option>
          ))}
        </Select>
        {outside && (
          <p id="empty-timeout-help" className="mt-1.5 text-warning">
            {words.timeoutOutside}
          </p>
        )}
      </div>
      <SwitchRow
        id="quiet-mode"
        label={words.quiet}
        help={words.quietHelp}
        checked={shown.quiet_mode}
        locked={isLocked('quiet_mode')}
        onChange={(value) => onSetting({ field: 'quiet_mode', value })}
      />
    </div>
  )
}

export interface SettingsScreenProps {
  deviceId: string
  email: string
  device: DeviceState
  connected: boolean
  change: SettingsChange | null
  updateRequest: UpdateRequest | null
  theme: Theme
  language: Language
  now: number
  onSetting: (choice: SettingChoice) => void
  onUpdate: (version: string, password: string) => void
  onTheme: (theme: Theme) => void
  onLanguage: (language: Language) => void
  onLogout: () => void
}

export function SettingsScreen(props: SettingsScreenProps) {
  const { deviceId, email, device, connected, change, theme, language, now, onSetting, onTheme, onLogout } = props
  const words = text.settings
  const isLocked = (field: SettingField) => settingBlock(field, change, device, connected) !== null
  const lastData = lastDataAt(device)

  return (
    <>
      <PageTitle className="text-2xl font-bold">{words.title}</PageTitle>
      <div className="mt-4 grid gap-7 wide:grid-cols-2 wide:gap-x-14">
        <Section id="settings-device" title={words.device.title}>
          <p className="mt-1 text-muted-foreground">{settingsStatusText(change, device, connected, now)}</p>
          {device.config !== null && (
            <DeviceControls inUse={device.config} change={change} isLocked={isLocked} onSetting={onSetting} />
          )}
        </Section>

        <div className="flex flex-col gap-7">
          <Section id="settings-theme" title={words.theme.title}>
            <p className="mt-1 text-muted-foreground">{words.theme.scope}</p>
            <ChoiceGroup
              aria-labelledby="settings-theme"
              className="mt-3"
              value={theme}
              onValueChange={(value) => {
                if (isTheme(value)) onTheme(value)
              }}
            >
              {THEMES.map((choice) => (
                <Choice key={choice} value={choice} icon={THEME_ICONS[choice]}>
                  {words.theme.choices[choice]}
                </Choice>
              ))}
            </ChoiceGroup>
          </Section>

          <Section id="settings-language" title={words.language.title}>
            <p className="mt-1 text-muted-foreground">{words.theme.scope}</p>
            <ChoiceGroup
              aria-labelledby="settings-language"
              className="mt-3 grid-cols-2"
              value={language}
              onValueChange={(value) => {
                if (isLanguage(value)) props.onLanguage(value)
              }}
            >
              {LANGUAGES.map((choice) => (
                // The name of a language is written in that language, also for a screen reader.
                <Choice key={choice} value={choice} lang={choice}>
                  {LANGUAGE_NAMES[choice]}
                </Choice>
              ))}
            </ChoiceGroup>
          </Section>

          <Section id="settings-info" title={words.info.title}>
            <dl className="mt-1.5">
              <Fact name={words.info.name}>{deviceId}</Fact>
              <Fact name={words.info.firmware}>{device.firmware ?? words.info.unknown}</Fact>
              <Fact name={words.info.lastData}>
                {lastData === null ? words.info.unknown : formatMoment(lastData, now)}
              </Fact>
            </dl>
          </Section>

          {device.update !== null && (
            <UpdateSection
              device={device}
              request={props.updateRequest}
              connected={connected}
              now={now}
              onUpdate={props.onUpdate}
            />
          )}

          <Section id="settings-account" title={words.account.title}>
            <p className="mt-1.5 wrap-break-word">{email}</p>
            <Button variant="quiet" size="small" className="mt-3" onClick={onLogout}>
              {words.account.logout}
            </Button>
          </Section>
        </div>
      </div>
    </>
  )
}
