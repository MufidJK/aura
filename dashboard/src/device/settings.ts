import type { CurrentConfig, DeviceMessage } from '../contract/messages.ts'
import { isTimeoutAllowed, type Settings } from '../contract/outgoing.ts'
import type { DeviceState } from './reduce.ts'
import { deviceOnline } from './selectors.ts'

export type SettingField = keyof Settings
export type SettingChoice = { [Field in SettingField]: { field: Field; value: Settings[Field] } }[SettingField]

interface Request {
  field: SettingField
  requested: Settings
}

/** The last change of a setting on this page. */
export type SettingsChange =
  | (Request & { phase: 'saving' | 'refused' | 'unknown' })
  | (Request & { phase: 'saved'; at: number })

export type SettingBlock =
  | 'waiting'
  | 'disconnected'
  | 'offline'
  | 'no_config'
  | 'timeout_first'
  | 'automatic_off'

/** Why this control is locked, or null. The session asks again right before it sends. */
export function settingBlock(
  field: SettingField,
  change: SettingsChange | null,
  device: DeviceState,
  connected: boolean,
): SettingBlock | null {
  if (change?.phase === 'saving') return 'waiting'
  if (!connected) return 'disconnected'
  if (deviceOnline(device) !== true) return 'offline'
  if (device.config === null) return 'no_config'
  const { empty_off, empty_timeout_s } = device.config
  // A change sends all three values, so the device would refuse any change with this time in it.
  if (!isTimeoutAllowed(empty_timeout_s)) return field === 'empty_timeout_s' ? null : 'timeout_first'
  return field === 'empty_timeout_s' && !empty_off ? 'automatic_off' : null
}

export function requestSettings(inUse: CurrentConfig, { field, value }: SettingChoice): SettingsChange {
  const { empty_off, empty_timeout_s, quiet_mode } = inUse
  return { phase: 'saving', field, requested: { empty_off, empty_timeout_s, quiet_mode, [field]: value } }
}

/** What a message of the device means for the change. */
export function followSettings(
  change: SettingsChange | null,
  message: DeviceMessage,
  retained: boolean,
  now: number,
): SettingsChange | null {
  if (change?.phase !== 'saving' && change?.phase !== 'unknown') return change
  if (message.kind === 'config/current') {
    const { requested, field } = change
    const { empty_off, empty_timeout_s, quiet_mode } = message.body
    const inUse =
      empty_off === requested.empty_off &&
      empty_timeout_s === requested.empty_timeout_s &&
      quiet_mode === requested.quiet_mode
    return inUse ? { phase: 'saved', field, requested, at: now } : change
  }
  if (message.kind === 'event' && change.phase === 'saving' && !retained) {
    const { type, detail } = message.body
    // A refused AC command has an `id`, a refused `config` has none.
    const refused = type === 'cmd_refused' && detail.source === 'app' && detail.id === undefined
    return refused ? { ...change, phase: 'refused' } : change
  }
  return change
}

/** The time is over, or the connection closed. */
export function giveUpSettings(change: SettingsChange | null): SettingsChange | null {
  return change?.phase === 'saving' ? { ...change, phase: 'unknown' } : change
}

/** The settings in use. Only the control that is being saved shows the new choice. */
export function shownSettings(change: SettingsChange | null, inUse: CurrentConfig): Settings {
  return change?.phase === 'saving' ? { ...inUse, [change.field]: change.requested[change.field] } : inUse
}
