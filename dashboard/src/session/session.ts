import type { BrokerUrl } from '../connection/broker-url.ts'
import type { ConnectionState, OpenTransport, SentMessage, Transport } from '../connection/transport.ts'
import { buildAcSet, buildConfig, isTimeoutAllowed, newCommandId, type Power } from '../contract/outgoing.ts'
import { createMessageParser } from '../contract/parse.ts'
import { acBlock, ANSWER_MS, followCommand, giveUp, isWaiting, type AcCommand } from '../device/control.ts'
import {
  connectionLost,
  countRejected,
  initialDeviceState,
  reduce,
  type DeviceState,
} from '../device/reduce.ts'
import {
  followSettings,
  giveUpSettings,
  requestSettings,
  settingBlock,
  type SettingChoice,
  type SettingsChange,
} from '../device/settings.ts'
import { clearLogin, loadLogin, saveLogin, type Login, type LoginStores } from './storage.ts'
import type { Tabs } from './tabs.ts'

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
      email: string
      command: AcCommand | null
      settings: SettingsChange | null
    }

type RoomSnapshot = Extract<SessionSnapshot, { screen: 'room' }>

export interface SessionOptions {
  brokerUrl: BrokerUrl
  deviceId: string
  stores: LoginStores
  openTransport: OpenTransport
  now: () => number
  tabs: Tabs
}

export type Session = ReturnType<typeof createSession>

const loginForm = (error: LoginError | null = null): SessionSnapshot => ({
  screen: 'login',
  busy: false,
  error,
})

const room = (email: string): RoomSnapshot => ({
  screen: 'room',
  connection: 'connecting',
  connectedAt: null,
  device: initialDeviceState,
  email,
  command: null,
  settings: null,
})

/** Waits at most 10 s for the answer to one message, and then makes sure it is not sent again. */
function createAnswerTimer(onTimeout: () => void) {
  let timer: ReturnType<typeof setTimeout> | undefined
  return {
    start(sent: SentMessage) {
      clearTimeout(timer)
      timer = setTimeout(() => {
        sent.withdraw()
        onTimeout()
      }, ANSWER_MS)
    },
    stop: () => clearTimeout(timer),
  }
}

/** Login, logout, and the live state of one device. It does not know about React or MQTT. */
export function createSession(options: SessionOptions) {
  const { brokerUrl, deviceId, stores, openTransport, now, tabs } = options
  const parseDeviceMessage = createMessageParser(deviceId)
  const listeners = new Set<() => void>()
  let snapshot: SessionSnapshot = { screen: 'starting' }
  let transport: Transport | null = null
  // Raised with every new or ended connection, so that a late call of an old one is ignored.
  let generation = 0
  let stopHearingTabs = () => {}

  const show = (next: SessionSnapshot) => {
    snapshot = next
    for (const listener of listeners) listener()
  }

  const updateRoom = (change: (current: RoomSnapshot) => Partial<RoomSnapshot>) => {
    if (snapshot.screen === 'room') show({ ...snapshot, ...change(snapshot) })
  }

  const commandTimer = createAnswerTimer(() =>
    updateRoom(({ command }) => ({ command: giveUp(command, now()) })),
  )
  const settingsTimer = createAnswerTimer(() =>
    updateRoom(({ settings }) => ({ settings: giveUpSettings(settings) })),
  )

  const hangUp = () => {
    generation += 1
    commandTimer.stop()
    settingsTimer.stop()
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
          updateRoom((current) => {
            if (!result.ok) return { device: countRejected(current.device) }
            const { message } = result
            const device = reduce(current.device, message, now(), retained)
            const command = followCommand(current.command, message, device, retained, now())
            const settings = followSettings(current.settings, message, retained, now())
            if (!isWaiting(command)) commandTimer.stop()
            if (settings?.phase !== 'saving') settingsTimer.stop()
            return { device, command, settings }
          })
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
    // The transport has already withdrawn what was on its way.
    commandTimer.stop()
    settingsTimer.stop()
    show({
      ...snapshot,
      connection: state,
      device: connectionLost(snapshot.device),
      command: giveUp(snapshot.command, now()),
      settings: giveUpSettings(snapshot.settings),
    })
  }

  const leave = () => {
    hangUp()
    clearLogin(stores)
    show(loginForm())
  }

  return {
    getSnapshot: () => snapshot,

    subscribe(listener: () => void) {
      listeners.add(listener)
      return () => void listeners.delete(listener)
    },

    start() {
      stopHearingTabs()
      stopHearingTabs = tabs.onLogout(() => {
        if (snapshot.screen === 'room') leave()
      })
      const saved = loadLogin(stores)
      if (saved === null) return show(loginForm())
      show(room(saved.email))
      open(saved, onRoomState)
    },

    stop() {
      stopHearingTabs()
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
          show(room(login.email))
          onRoomState(state)
        } else if (state === 'refused' || state === 'unreachable') {
          hangUp()
          show(loginForm(state))
        }
      })
    },

    logout() {
      leave()
      tabs.tellLogout()
    },

    /** One press is at most one message. Nothing is tried again. */
    sendAc(power: Power) {
      if (snapshot.screen !== 'room' || transport === null) return
      const { device, connection, command } = snapshot
      const block = acBlock(power, command, device, connection === 'connected', now())
      if (block !== null && block !== 'disconnected') return
      const id = newCommandId()
      const sent = block === null ? transport.publish('cmd', buildAcSet(id, power)) : null
      if (sent === null) return show({ ...snapshot, command: { phase: 'not_sent', power } })
      commandTimer.start(sent)
      show({ ...snapshot, command: { phase: 'sending', id, power } })
    },

    changeSetting(choice: SettingChoice) {
      if (snapshot.screen !== 'room' || transport === null) return
      const { device, connection, settings } = snapshot
      if (device.config === null) return
      if (settingBlock(choice.field, settings, device, connection === 'connected') !== null) return
      const change = requestSettings(device.config, choice)
      if (!isTimeoutAllowed(change.requested.empty_timeout_s)) return
      const sent = transport.publish('config', buildConfig(change.requested))
      // Never sent: the control keeps showing the setting in use, and the banner says why.
      if (sent === null) return
      settingsTimer.start(sent)
      show({ ...snapshot, settings: change })
    },
  }
}
