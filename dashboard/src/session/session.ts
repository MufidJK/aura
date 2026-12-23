import type { BrokerUrl } from '../connection/broker-url.ts'
import type { ConnectionState, OpenTransport, Transport } from '../connection/transport.ts'
import { createMessageParser } from '../contract/parse.ts'
import {
  connectionLost,
  countRejected,
  initialDeviceState,
  reduce,
  type DeviceState,
} from '../device/reduce.ts'
import { clearLogin, loadLogin, saveLogin, type Login, type LoginStores } from './storage.ts'

export type LoginError = 'refused' | 'unreachable' | 'address'
export type RoomConnection = Exclude<ConnectionState, 'refused' | 'closed'>

export type SessionSnapshot =
  /** Before the saved login has been looked up. */
  | { screen: 'starting' }
  | { screen: 'login'; busy: boolean; error: LoginError | null }
  | {
      screen: 'room'
      connection: RoomConnection
      /** Start of the present connection, to notice that a device never sends anything. */
      connectedAt: number | null
      device: DeviceState
    }

export interface SessionOptions {
  brokerUrl: BrokerUrl
  deviceId: string
  stores: LoginStores
  openTransport: OpenTransport
  now: () => number
}

export type Session = ReturnType<typeof createSession>

const loginForm = (error: LoginError | null = null): SessionSnapshot => ({
  screen: 'login',
  busy: false,
  error,
})

const room = (connection: RoomConnection): SessionSnapshot => ({
  screen: 'room',
  connection,
  connectedAt: null,
  device: initialDeviceState,
})

/** Login, logout, and the live state of one device. It does not know about React or MQTT. */
export function createSession(options: SessionOptions) {
  const { brokerUrl, deviceId, stores, openTransport, now } = options
  const parseDeviceMessage = createMessageParser(deviceId)
  const listeners = new Set<() => void>()
  let snapshot: SessionSnapshot = { screen: 'starting' }
  let transport: Transport | null = null
  // Raised with every new or ended connection, so that a late call of an old one is ignored.
  let generation = 0

  const show = (next: SessionSnapshot) => {
    snapshot = next
    for (const listener of listeners) listener()
  }

  const updateDevice = (change: (device: DeviceState) => DeviceState) => {
    if (snapshot.screen === 'room') show({ ...snapshot, device: change(snapshot.device) })
  }

  const hangUp = () => {
    generation += 1
    transport?.disconnect()
    transport = null
  }

  const open = (login: Login, onState: (state: ConnectionState) => void) => {
    if (!brokerUrl.ok) return show(loginForm('address'))
    hangUp()
    const own = generation
    const opened = openTransport(
      { url: brokerUrl.url, deviceId, username: login.email, password: login.password },
      {
        onState: (state) => {
          if (own === generation) onState(state)
        },
        onMessage: (topic, payload, retained) => {
          if (own !== generation) return
          const result = parseDeviceMessage(topic, payload)
          updateDevice((device) =>
            result.ok ? reduce(device, result.message, now(), retained) : countRejected(device),
          )
        },
      },
    )
    if (own === generation) transport = opened
    else opened.disconnect()
  }

  const onRoomState = (state: ConnectionState) => {
    if (snapshot.screen !== 'room' || state === 'closed') return
    if (state === 'refused') {
      hangUp()
      clearLogin(stores)
      return show(loginForm('refused'))
    }
    if (state === 'connected') return show({ ...snapshot, connection: state, connectedAt: now() })
    show({ ...snapshot, connection: state, device: connectionLost(snapshot.device) })
  }

  return {
    getSnapshot: () => snapshot,

    subscribe(listener: () => void) {
      listeners.add(listener)
      return () => void listeners.delete(listener)
    },

    start() {
      const saved = loadLogin(stores)
      if (saved === null) return show(loginForm())
      show(room('connecting'))
      open(saved, onRoomState)
    },

    stop() {
      hangUp()
      show({ screen: 'starting' })
    },

    login(login: Login, remember: boolean) {
      if (snapshot.screen !== 'login' || snapshot.busy) return
      show({ screen: 'login', busy: true, error: null })
      open(login, (state) => {
        if (snapshot.screen === 'room') return onRoomState(state)
        if (state === 'connected') {
          saveLogin(stores, login, remember)
          show(room('connecting'))
          onRoomState(state)
        } else if (state === 'refused' || state === 'unreachable') {
          hangUp()
          show(loginForm(state))
        }
      })
    },

    logout() {
      hangUp()
      clearLogin(stores)
      show(loginForm())
    },
  }
}
