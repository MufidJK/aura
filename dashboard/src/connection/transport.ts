import type { CommandTopicKind } from '../contract/topics.ts'

export type ConnectionState =
  | 'connecting'
  | 'connected'
  /** The connection was there and is gone. It is tried again. */
  | 'reconnecting'
  /** Wrong email or password. It is not tried again. */
  | 'refused'
  /** The first connection has not worked yet. It is tried again. */
  | 'unreachable'
  | 'closed'

export interface TransportOptions {
  url: string
  deviceId: string
  username: string
  password: string
}

export interface TransportListeners {
  onState: (state: ConnectionState) => void
  onMessage: (topic: string, payload: Uint8Array, retained: boolean) => void
}

/** A message that was handed to the network. Whether it arrived is only known from an answer. */
export interface SentMessage {
  /** Makes sure that it is not sent again. It cannot call back what already left. */
  withdraw: () => void
}

/** A live connection to one device. */
export interface Transport {
  /**
   * Sends now or never. `null`: nothing was sent, and nothing is kept for later. When the
   * connection closes, a message without an acknowledgement is withdrawn before `onState`.
   */
  publish: (kind: CommandTopicKind, payload: string) => SentMessage | null
  /** Ends the connection. After it, no listener is called again. */
  disconnect: () => void
}

export type OpenTransport = (options: TransportOptions, listeners: TransportListeners) => Transport
