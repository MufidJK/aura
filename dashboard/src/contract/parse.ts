import { schemas, type DeviceMessage } from './messages.ts'
import { parseTopic } from './topics.ts'

export type RejectReason =
  | 'unknown_topic'
  | 'too_large'
  | 'invalid_json'
  | 'unsupported_version'
  | 'invalid_shape'

export type ParseResult =
  | { ok: true; message: DeviceMessage }
  | { ok: false; reason: RejectReason }

const MAX_BYTES = 4096

const reject = (reason: RejectReason): ParseResult => ({ ok: false, reason })

function versionOf(value: unknown): unknown {
  return typeof value === 'object' && value !== null && 'v' in value ? value.v : undefined
}

/** Returns `parseDeviceMessage(topic, payload)` for one device. It never throws. */
export function createMessageParser(deviceId: string) {
  return function parseDeviceMessage(topic: string, payload: Uint8Array | string): ParseResult {
    const kind = parseTopic(deviceId, topic)
    if (kind === null) return reject('unknown_topic')

    // The length of a text is never more than its bytes, so a huge one is not encoded first.
    if (payload.length > MAX_BYTES) return reject('too_large')
    const bytes = typeof payload === 'string' ? new TextEncoder().encode(payload) : payload
    if (bytes.byteLength > MAX_BYTES) return reject('too_large')

    let value: unknown
    try {
      value = JSON.parse(new TextDecoder('utf-8', { fatal: true }).decode(bytes))
    } catch {
      return reject('invalid_json')
    }

    if (typeof value !== 'object' || value === null || Array.isArray(value)) {
      return reject('invalid_shape')
    }
    if (versionOf(value) !== 1) return reject('unsupported_version')

    const result = schemas[kind].safeParse(value)
    if (!result.success) return reject('invalid_shape')
    return { ok: true, message: { kind, body: result.data } as DeviceMessage }
  }
}
