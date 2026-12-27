import type { BrokerUrl } from '../connection/broker-url.ts'
import type { ConnectionState, OpenTransport, SentMessage, Transport } from '../connection/transport.ts'
import {
  buildAcSet,
  buildConfig,
  buildOtaStart,
  isTimeoutAllowed,
  newCommandId,
  type Power,
} from '../contract/outgoing.ts'
import type { DeviceMessage } from '../contract/messages.ts'
import { createMessageParser } from '../contract/parse.ts'
import { acBlock, ANSWER_MS, followCommand, giveUp, isWaiting, type AcCommand } from '../device/control.ts'
import {
  connectionLost,
  countRejected,
  initialDeviceState,
  reduce,
  type DeviceState,
} from '../device/reduce.ts'
import { deviceOnline } from '../device/selectors.ts'
import {
  followSettings,
  giveUpSettings,
  requestSettings,
  settingBlock,
  type SettingChoice,
  type SettingsChange,
} from '../device/settings.ts'
import { withFrame } from '../radar/history.ts'
import { framesUntil, limitsOf, toFrame } from '../radar/live.ts'
import type { RadarFrame, RadarSource } from '../radar/types.ts'
import { proofOf } from '../update/proof.ts'
import { followUpdate, giveUpUpdate, updateBlock, type UpdateRequest } from '../update/request.ts'
import { createRadarRequests } from './radar-requests.ts'
import { clearLogin, loadLogin, saveLogin, type Login, type LoginStores } from './storage.ts'
import type { Tabs } from './tabs.ts'
import type { Visibility } from './visibility.ts'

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
      updateRequest: UpdateRequest | null
      /** The device does not know live radar data. It is not asked until the page is opened again. */
      radarRefused: boolean
    }

type RoomSnapshot = Extract<SessionSnapshot, { screen: 'room' }>

export interface SessionOptions {
  brokerUrl: BrokerUrl
  deviceId: string
  stores: LoginStores
  openTransport: OpenTransport
  now: () => number
  tabs: Tabs
  visibility: Visibility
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
  updateRequest: null,
  radarRefused: false,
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
  const { brokerUrl, deviceId, stores, openTransport, now, tabs, visibility } = options
  const parseDeviceMessage = createMessageParser(deviceId)
  const listeners = new Set<() => void>()
  let snapshot: SessionSnapshot = { screen: 'starting' }
  let transport: Transport | null = null
  // Raised with every new or ended connection, so that a late call of an old one is ignored.
  let generation = 0
  let stopHearingTabs = () => {}
  // Not in the snapshot: one frame per second would draw the whole app again.
  let frames: readonly RadarFrame[] = []
  const radarPages = new Set<{ onFrame: (frame: RadarFrame) => void }>()
  let stopWatchingTab = () => {}

  const show = (next: SessionSnapshot) => {
    snapshot = next
    followRadar()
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
  const updateTimer = createAnswerTimer(() =>
    updateRoom(({ updateRequest }) => ({ updateRequest: giveUpUpdate(updateRequest) })),
  )

  const radarRequests = createRadarRequests({
    now,
    publish: (payload) => transport?.publish('cmd', payload) ?? null,
    onRefused: () => updateRoom(() => ({ radarRefused: true })),
  })

  /** Older firmware sends no `radar/setup`. It would refuse, and every member would see that event. */
  const mayAskRadar = () =>
    radarPages.size > 0 &&
    visibility.isVisible() &&
    snapshot.screen === 'room' &&
    snapshot.connection === 'connected' &&
    deviceOnline(snapshot.device) === true &&
    snapshot.device.radarSetup !== null &&
    !snapshot.radarRefused

  function followRadar() {
    radarRequests.follow(mayAskRadar())
  }

  /** True when the message is only about live radar data. Then the snapshot stays as it is. */
  const takeRadarMessage = (message: DeviceMessage, retained: boolean): boolean => {
    if (message.kind === 'radar/live') {
      // The contract does not retain it. If a broker does, its age is unknown.
      if (retained || snapshot.screen !== 'room') return true
      const frame = toFrame(message.body, now())
      frames = withFrame(frames, frame)
      for (const { onFrame } of [...radarPages]) onFrame(frame)
      return true
    }
    if (message.kind === 'cmd/result') return !retained && radarRequests.answer(message.body.id, message.body.ok)
    // The device came or went, maybe in a restart that we did not see: its live session is gone.
    if (message.kind === 'status' && !retained) radarRequests.follow(false)
    return false
  }

  const hangUp = () => {
    generation += 1
    commandTimer.stop()
    settingsTimer.stop()
    updateTimer.stop()
    radarRequests.follow(false)
    frames = []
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
          if (result.ok && takeRadarMessage(result.message, retained)) return
          updateRoom((current) => {
            if (!result.ok) return { device: countRejected(current.device) }
            const { message } = result
            const device = reduce(current.device, message, now(), retained)
            const command = followCommand(current.command, message, device, retained, now())
            const settings = followSettings(current.settings, message, retained, now())
            const updateRequest = followUpdate(current.updateRequest, message, retained, now())
            if (!isWaiting(command)) commandTimer.stop()
            if (settings?.phase !== 'saving') settingsTimer.stop()
            // After a yes it still waits: for the first message about the update.
            if (updateRequest?.phase !== 'sending' && updateRequest?.phase !== 'accepted') updateTimer.stop()
            return { device, command, settings, updateRequest }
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
    updateTimer.stop()
    show({
      ...snapshot,
      connection: state,
      device: connectionLost(snapshot.device),
      command: giveUp(snapshot.command, now()),
      settings: giveUpSettings(snapshot.settings),
      updateRequest: giveUpUpdate(snapshot.updateRequest),
    })
  }

  const leave = () => {
    hangUp()
    clearLogin(stores)
    show(loginForm())
  }

  let known: Pick<RadarSource, 'limits'> & { setup: DeviceState['radarSetup'] } = { setup: null, limits: null }
  const radar: RadarSource = {
    get limits() {
      const setup = snapshot.screen === 'room' ? snapshot.device.radarSetup : null
      // The same object until the setup changes, so that the charts are not drawn for nothing.
      if (setup !== known.setup) known = { setup, limits: limitsOf(setup) }
      return known.limits
    },

    past: (time) => framesUntil(frames, time),

    start(onFrame) {
      const page = { onFrame }
      if (radarPages.size === 0) stopWatchingTab = visibility.onChange(followRadar)
      radarPages.add(page)
      if (snapshot.screen === 'room' && snapshot.radarRefused) updateRoom(() => ({ radarRefused: false }))
      followRadar()
      return () => {
        if (!radarPages.delete(page) || radarPages.size > 0) return
        stopWatchingTab()
        followRadar()
      }
    },
  }

  return {
    /** For the Radar page. What it asks for, and when, stays in here. */
    radar,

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

    /** The password stays in here: only a proof of it is sent. */
    async startUpdate(version: string, password: string) {
      if (snapshot.screen !== 'room') return
      const { device, connection, updateRequest } = snapshot
      if (updateBlock(updateRequest, device, connection === 'connected', now()) !== null) return
      const id = newCommandId()
      updateRoom(() => ({ updateRequest: { phase: 'sending', id, version } }))
      const proof = await proofOf(password, deviceId, version, id).catch(() => null)
      // Meanwhile the connection can be gone, or the member.
      const current = snapshot.screen === 'room' ? snapshot.updateRequest : null
      if (current?.phase !== 'sending' || current.id !== id) return
      const sent = proof === null ? null : (transport?.publish('cmd', buildOtaStart(id, version, proof)) ?? null)
      if (sent === null) return updateRoom(() => ({ updateRequest: { phase: 'not_sent', version } }))
      updateTimer.start(sent)
    },
  }
}
