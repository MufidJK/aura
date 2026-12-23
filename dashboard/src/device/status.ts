import type { RoomConnection } from '../session/session.ts'

export type Status = 'online' | 'offline' | 'checking' | 'disconnected'

/** One word for our connection and the device together. Without a connection, the device is a guess. */
export function statusOf(connection: RoomConnection, online: boolean | null): Status {
  if (connection === 'reconnecting' || connection === 'unreachable') return 'disconnected'
  if (connection === 'connecting' || online === null) return 'checking'
  return online ? 'online' : 'offline'
}
