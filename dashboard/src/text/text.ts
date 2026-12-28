import type { EventDetail, Reason, UpdateStatus } from '../contract/messages.ts'
import type { Power } from '../contract/outgoing.ts'
import { SUCCESS_SHOWN_MS, type AcCommand } from '../device/control.ts'
import type { DeviceEvent, DeviceState } from '../device/reduce.ts'
import { deviceOnline } from '../device/selectors.ts'
import type { SettingsChange } from '../device/settings.ts'
import { ZONE_CM, type RadarKind, type ZoneHit } from '../radar/types.ts'
import { lockedSeconds, type UpdateRequest } from '../update/request.ts'
import { en } from './en.ts'
import { formatCountdown, formatMetres, formatShortMetres, formatWhole } from './format.ts'
import { id, type Words } from './id.ts'
import { getLanguage, onLanguage, type Language } from './language.ts'

export const WORDS: Record<Language, Words> = { id, en }

/**
 * The words of the chosen language. It is a live binding: read it while drawing or in a function,
 * and never keep a part of it in a constant of a module.
 */
export let text: Words = WORDS[getLanguage()]
onLanguage((language) => {
  text = WORDS[language]
})

// Object.hasOwn, because the words come from a message: "constructor" is not a reason.
function lookUp<T>(words: Record<string, string>, key: string | null | undefined, other: T): string | T {
  return key && Object.hasOwn(words, key) ? words[key]! : other
}

const reasonText = (reason: string | null | undefined): string =>
  lookUp(text.reasons, reason, text.unknownReason)

/** A length of time in words: "7 menit", "1 jam", "1 menit 30 detik". */
export function formatDuration(seconds: number): string {
  const { duration } = text
  if (seconds >= 3600 && seconds % 3600 === 0) return duration.hours(seconds / 3600)
  const minutes = Math.floor(seconds / 60)
  const rest = Math.round(seconds % 60)
  if (rest === 0) return duration.minutes(minutes)
  return minutes === 0 ? duration.seconds(rest) : `${duration.minutes(minutes)} ${duration.seconds(rest)}`
}

/** `retrySeconds` is 0 when there is no time to wait, or when the button already shows it. */
export function refusedText(power: Power, reason: string | null, retrySeconds: number): string {
  return [
    text.ac.refused(power, reasonText(reason)),
    reason === 'no_code' ? text.ac.learnCode : null,
    retrySeconds > 0 ? text.ac.tryAgain(formatCountdown(retrySeconds)) : null,
  ]
    .filter((part) => part !== null)
    .join(' ')
}

const isRecent = (at: number, now: number) => now - at < SUCCESS_SHOWN_MS

/** The line under the AC button, or null when there is nothing to say. */
export function acAnswerText(command: AcCommand | null, now: number, retrySeconds: number): string | null {
  switch (command?.phase) {
    case 'accepted':
      return isRecent(command.at, now) ? text.ac.accepted : null
    case 'refused':
      return refusedText(command.power, command.reason, retrySeconds)
    case 'unknown':
      return text.ac.noAnswer
    case 'not_sent':
      return text.ac.notSent
    default:
      return null
  }
}

/** How the last change of a setting ended, or null. */
export function settingsOutcomeText(change: SettingsChange | null, now: number): string | null {
  const words = text.settings.device.status
  if (change === null || change.phase === 'saving') return null
  if (change.phase === 'saved') return isRecent(change.at, now) ? words.saved : null
  return words[change.phase]
}

/** The line under the title "Alat". */
export function settingsStatusText(
  change: SettingsChange | null,
  device: DeviceState,
  connected: boolean,
  now: number,
): string {
  const words = text.settings.device.status
  if (device.config === null) return words.waiting
  if (change?.phase === 'saving') return words.saving
  if (change?.phase === 'unknown') return words.unknown
  if (!connected || deviceOnline(device) !== true) return words.offline
  return settingsOutcomeText(change, now) ?? words.idle
}

const UPDATE_REASONS: readonly string[] = [
  'update_locked',
  'wrong_password',
  'update_running',
  'update_trial',
  'not_newer',
  'failed_before',
  'ac_on',
  'ir_busy',
] satisfies Reason[]

/** What the device says about an update, or null when it never had one. */
export function updateProgressText(update: UpdateStatus | null): string | null {
  const words = text.settings.update
  switch (update?.state) {
    case 'downloading':
      return words.downloading(update.version, update.progress_pct)
    case 'restarting':
      return words.restarting(update.version)
    case 'trial':
      return words.trial(update.version)
    case 'idle': {
      const { last } = update
      if (last === null) return null
      if (last.ok) return words.installed(last.version)
      return words.notInstalled(last.version, lookUp(words.failures, last.reason, text.unknownReason))
    }
    default:
      return null
  }
}

/** The line under the button, or null. */
export function updateAnswerText(request: UpdateRequest | null, now: number): string | null {
  switch (request?.phase) {
    case 'refused': {
      const wait = lockedSeconds(request, now)
      const refused = text.settings.update.refused(reasonText(request.reason))
      return wait > 0 ? `${refused} ${text.ac.tryAgain(formatCountdown(wait))}` : refused
    }
    case 'unknown':
      return text.settings.update.noAnswer
    case 'not_sent':
      return text.settings.update.notSent
    default:
      return null
  }
}

/** For the live region: without the countdown and the percentage, which would be read all the time. */
export function updateAnnouncement(request: UpdateRequest | null, update: UpdateStatus | null): string | null {
  const answer = updateAnswerText(request, Infinity)
  if (answer !== null) return answer
  return update === null || update.state === 'downloading' || update.state === 'idle' ? null : updateProgressText(update)
}

function refusedEventText({ reason, source, id }: EventDetail): string {
  const { events } = text
  if (reason && UPDATE_REASONS.includes(reason)) return events.updateRefused(reasonText(reason))
  if (source === 'automation' && reason !== 'automation_on') return events.autoRefused(reasonText(reason))
  const refused = source === 'app' && id === undefined ? events.settingRefused : events.commandRefused
  return refused(reasonText(reason))
}

export function eventText(type: DeviceEvent['type'], detail: EventDetail): string {
  const { events } = text
  switch (type) {
    case 'boot':
      return events.boot
    case 'auto_off':
      return detail.empty_for_s === undefined
        ? events.autoOff
        : events.autoOffAfter(formatWhole(detail.empty_for_s / 60))
    case 'ac_changed':
      return events.acChanged(detail.power === 'on' ? 'on' : 'off', lookUp(events.sources, detail.source, ''))
    case 'schedule_run':
      return events.scheduleRun
    case 'remote_seen':
      if (detail.power === 'on') return events.remoteOn
      if (detail.power === 'off') return events.remoteOff
      return events.remoteUsed
    case 'cmd_refused':
      return refusedEventText(detail)
    case 'sensor_error':
      return events.sensorBroken(lookUp(events.sensors, detail.sensor, events.otherSensor))
    case 'sensor_ok':
      return events.sensorFine(lookUp(events.sensors, detail.sensor, events.otherSensor))
    case 'ac_on_room_empty':
      return events.acOnRoomEmpty
    case 'room_too_hot':
      return events.roomTooHot
    case 'unknown':
      return events.unknown
  }
}

/** A limit of 0 means that the radar does not use this zone, and null that nobody knows it. */
function zoneValues(energy: number, limit: number | null): string {
  const words = text.radar.zone
  const value = words.energy(energy)
  if (limit === null) return value
  return `${value}, ${limit > 0 ? words.limit(limit) : words.unused}`
}

export const zoneText = (zone: number, energy: number, limit: number | null): string =>
  `${text.radar.zone.name(zone)}: ${zoneValues(energy, limit)}`

export const strongestZoneText = (zone: number, energy: number, limit: number | null): string =>
  `${text.radar.zone.strongest(zone)}: ${zoneValues(energy, limit)}`

const hitsText = (name: string, hits: readonly ZoneHit[]): string =>
  `${name} ${hits.map(({ zone, energy, limit }) => `${zone}: ${energy} (${limit})`).join(', ')}`

/** The second line of an entry in the radar log. Somebody can be there without a zone above its limit. */
export function radarLogText(kind: RadarKind, move: readonly ZoneHit[], still: readonly ZoneHit[]): string {
  const words = text.radar.log
  const parts = [
    move.length > 0 ? hitsText(words.move, move) : null,
    still.length > 0 ? hitsText(words.still, still) : null,
  ].filter((part) => part !== null)
  if (parts.length > 0) return parts.join('. ')
  return kind === 'empty' ? words.nothing : text.radar.kinds[kind]
}

const farthestText = (zone: number): string => `${zone} (${formatShortMetres(zone * ZONE_CM)})`

/** The farthest zone for moving and for still. */
export const farthestZoneText = (move: number, still: number): string =>
  move === still ? farthestText(move) : text.radar.setup.farthestBoth(farthestText(move), farthestText(still))

/** A distance in a chart or in the log. */
export const radarDistanceText = (centimetres: number | null): string =>
  centimetres === null ? text.radar.times.noDistance : `${formatMetres(centimetres)} m`

/** Without a value, the light sensor did not answer. That is not the same as darkness. */
export const luxText = (lux: number | null): string =>
  lux === null ? text.radar.times.unknown : `${formatWhole(lux)} lux`
