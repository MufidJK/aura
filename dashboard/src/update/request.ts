import type { DeviceMessage } from '../contract/messages.ts'
import type { DeviceState } from '../device/reduce.ts'
import { deviceOnline } from '../device/selectors.ts'

/** The last update that this page asked for, until the device tells about it itself. */
export type UpdateRequest =
  | { phase: 'sending'; id: string; version: string }
  | { phase: 'accepted'; id: string; version: string }
  | { phase: 'refused'; id: string; version: string; at: number; reason: string | null; retryAfterS: number }
  /** It left, and nobody knows whether it arrived. */
  | { phase: 'unknown'; id: string; version: string }
  /** It never left. */
  | { phase: 'not_sent'; version: string }

export type UpdateBlock = 'waiting' | 'disconnected' | 'offline' | 'old_firmware' | 'running' | 'ac_on' | 'locked'

/** Seconds until the device listens again after too many wrong passwords. */
export function lockedSeconds(request: UpdateRequest | null, now: number): number {
  if (request?.phase !== 'refused') return 0
  return Math.max(0, Math.ceil(request.retryAfterS - Math.max(0, now - request.at) / 1000))
}

/** Why no update can be asked for now, or null. The device checks everything again. */
export function updateBlock(
  request: UpdateRequest | null,
  device: DeviceState,
  connected: boolean,
  now: number,
): UpdateBlock | null {
  if (request?.phase === 'sending' || request?.phase === 'accepted') return 'waiting'
  if (!connected) return 'disconnected'
  if (deviceOnline(device) !== true) return 'offline'
  if (device.update === null) return 'old_firmware'
  if (device.update.state !== 'idle') return 'running'
  if (device.ac?.body.ac.power === 'on') return 'ac_on'
  return lockedSeconds(request, now) > 0 ? 'locked' : null
}

/** What a message of the device means for the request. */
export function followUpdate(
  request: UpdateRequest | null,
  message: DeviceMessage,
  retained: boolean,
  now: number,
): UpdateRequest | null {
  if (request === null) return null
  if (message.kind === 'update' && request.phase !== 'sending') {
    // From here on the device tells how it goes, also when its answer to us was lost. A retained
    // message can be from before the request.
    const { body } = message
    const installed = body.state === 'idle' && body.last?.ok === true && body.last.version === request.version
    return retained && body.state === 'idle' && !installed ? request : null
  }
  if (message.kind !== 'cmd/result' || retained) return request
  if (request.phase !== 'sending' && request.phase !== 'unknown') return request
  const { id, ok, reason, retry_after_s } = message.body
  if (id !== request.id) return request
  const { version } = request
  if (ok) return { phase: 'accepted', id, version }
  return { phase: 'refused', id, version, at: now, reason: reason ?? null, retryAfterS: retry_after_s ?? 0 }
}

/** The time is over, or the connection closed. */
export function giveUpUpdate(request: UpdateRequest | null): UpdateRequest | null {
  if (request?.phase !== 'sending' && request?.phase !== 'accepted') return request
  return { phase: 'unknown', id: request.id, version: request.version }
}
