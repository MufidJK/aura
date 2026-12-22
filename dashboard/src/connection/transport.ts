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

/** A live connection to one device. This version can only listen. */
export interface Transport {
  /** Ends the connection. After it, no listener is called again. */
  disconnect: () => void
}

export type OpenTransport = (options: TransportOptions, listeners: TransportListeners) => Transport
