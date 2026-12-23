import type { DeviceMessage } from '../contract/messages.ts'
import type { Power } from '../contract/outgoing.ts'
import type { DeviceState } from './reduce.ts'
import { compressorWaitSeconds, deviceOnline } from './selectors.ts'

/** How long an answer is waited for, from the moment of the press. */
export const ANSWER_MS = 10_000
export const SUCCESS_SHOWN_MS = 30_000
/** The device refuses a command less than 2 s after the last one. */
export const SETTLED_MS = 2_000

/** The last AC command of this page, from the press to what is known about it. */
export type AcCommand =
  /** It left. No answer yet. */
  | { phase: 'sending'; id: string; power: Power }
  /** The device said yes. The new `state` follows right after. */
  | { phase: 'settling'; id: string; power: Power }
  | { phase: 'accepted'; id: string; power: Power; at: number }
  | { phase: 'refused'; id: string; power: Power; at: number; reason: string | null; retryAfterS: number }
  /** It left, and nobody knows whether it arrived. */
  | { phase: 'unknown'; id: string; power: Power }
  /** It never left. */
  | { phase: 'not_sent'; power: Power }

export type AcBlock = 'waiting' | 'disconnected' | 'offline' | 'no_state' | 'resting' | 'retry' | 'settled'

export function isWaiting(command: AcCommand | null): boolean {
  return command?.phase === 'sending' || command?.phase === 'settling'
}

/** It did not work, or nobody knows. */
function hasFailed(command: AcCommand): boolean {
  return command.phase === 'refused' || command.phase === 'unknown' || command.phase === 'not_sent'
}

/** Seconds until the refused command may be tried again. */
export function retrySeconds(command: AcCommand | null, now: number): number {
  if (command?.phase !== 'refused') return 0
  const elapsed = Math.max(0, now - command.at)
  return Math.max(0, Math.ceil(command.retryAfterS - elapsed / 1000))
}

/** The countdown of "on": what the last `state` says, or what a refusal said if that is longer. */
export function onWaitSeconds(command: AcCommand | null, device: DeviceState, now: number): number {
  const refusedForRest =
    command?.phase === 'refused' && command.power === 'on' && command.reason === 'compressor_wait'
  return Math.max(compressorWaitSeconds(device, now), refusedForRest ? retrySeconds(command, now) : 0)
}

/** "on" turns into "off" under the finger: a double tap would otherwise ask for both. */
function hasJustSettled(command: AcCommand | null, now: number): boolean {
  if (command?.phase !== 'accepted') return false
  // The clock of the screen can be up to a second behind the answer.
  return Math.abs(now - command.at) < SETTLED_MS
}

/**
 * Why this command cannot be given now, or null when it can. The screen and the session both ask,
 * so an old screen cannot send. "Off" is never blocked by the compressor countdown.
 */
export function acBlock(
  power: Power,
  command: AcCommand | null,
  device: DeviceState,
  connected: boolean,
  now: number,
): AcBlock | null {
  if (isWaiting(command)) return 'waiting'
  if (!connected) return 'disconnected'
  if (deviceOnline(device) !== true) return 'offline'
  if (device.ac === null) return 'no_state'
  if (power === 'on' && onWaitSeconds(command, device, now) > 0) return 'resting'
  if (hasJustSettled(command, now)) return 'settled'
  if (command?.power === power && retrySeconds(command, now) > 0) return 'retry'
  return null
}

/** What a message of the device means for the command. `device` already has the message. */
export function followCommand(
  command: AcCommand | null,
  message: DeviceMessage,
  device: DeviceState,
  retained: boolean,
  now: number,
): AcCommand | null {
  if (command === null) return command
  const inRequestedState = device.ac?.body.ac.power === command.power
  // "AC belum dinyalakan" under "AC menyala" would be wrong, whoever turned it on.
  if (message.kind === 'state' && inRequestedState && hasFailed(command)) return null
  if (retained) return command

  if (message.kind === 'state' && command.phase === 'settling' && inRequestedState) {
    return { phase: 'accepted', id: command.id, power: command.power, at: now }
  }
  if (message.kind !== 'cmd/result') return command
  // Also after "unknown": a late answer is better than none.
  if (command.phase !== 'sending' && command.phase !== 'unknown') return command
  const { id, ok, reason, retry_after_s } = message.body
  if (id !== command.id) return command

  const { power } = command
  if (!ok) return { phase: 'refused', id, power, at: now, reason: reason ?? null, retryAfterS: retry_after_s ?? 0 }
  if (command.phase === 'sending' && !inRequestedState) return { phase: 'settling', id, power }
  return { phase: 'accepted', id, power, at: now }
}

/** The time is over, or the connection closed. */
export function giveUp(command: AcCommand | null, now: number): AcCommand | null {
  if (command?.phase === 'sending') return { phase: 'unknown', id: command.id, power: command.power }
  if (command?.phase === 'settling') {
    return { phase: 'accepted', id: command.id, power: command.power, at: now }
  }
  return command
}
