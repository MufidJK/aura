import type {
  Cooling,
  DeviceMessage,
  EventMessage,
  RadarSetup,
  StateMessage,
  StatusMessage,
  TelemetryMessage,
  UpdateStatus,
} from '../contract/messages.ts'

export interface DeviceEvent {
  key: number
  at: number
  /** `ac_changed` is not a message: the device sends no event for these, see `reduce`. */
  type: EventMessage['type'] | 'ac_changed'
  detail: EventMessage['detail']
}

/** `exact: false` means "not later than": the change itself was not seen. */
export interface ChangeTime {
  at: number
  exact: boolean
}

export interface DeviceState {
  status: StatusMessage | null
  /** When the device came online, or was seen online for the first time. null: offline or unknown. */
  onlineSince: number | null
  /** The last version seen: the offline message has none. */
  firmware: string | null
  telemetry: { body: TelemetryMessage; receivedAt: number } | null
  outletSeen: boolean
  ac: {
    body: StateMessage
    receivedAt: number
    retained: boolean
    changed: ChangeTime | null
  } | null
  /** True while no message can have been missed since the last `state`. */
  acFollowed: boolean
  config: Extract<DeviceMessage, { kind: 'config/current' }>['body'] | null
  /** null: no message, so this firmware does not know live radar data. */
  radarSetup: RadarSetup | null
  /** The last AC sessions of the room. null: no message, so this firmware does not keep them. */
  cooling: Cooling | null
  /** How an update of the firmware goes. null: no message, so this firmware cannot update itself. */
  update: UpdateStatus | null
  events: DeviceEvent[]
  nextEventKey: number
  rejected: number
}

const MAX_EVENTS = 50
// `automation` and `remote` have their own event, so they would give two lines for one change.
const SOURCES_WITHOUT_EVENT = ['app', 'button', 'local']

export const initialDeviceState: DeviceState = {
  status: null,
  onlineSince: null,
  firmware: null,
  telemetry: null,
  outletSeen: false,
  ac: null,
  acFollowed: false,
  config: null,
  radarSetup: null,
  cooling: null,
  update: null,
  events: [],
  nextEventKey: 0,
  rejected: 0,
}

/** Device time if the device has one, otherwise the time of arrival. In milliseconds. */
export function shownTime(ts: number | null, receivedAt: number): number {
  return ts === null ? receivedAt : ts * 1000
}

export function reduce(
  state: DeviceState,
  message: DeviceMessage,
  receivedAt: number,
  retained: boolean,
): DeviceState {
  switch (message.kind) {
    case 'status': {
      // A live status means that the device came or went, so an AC change can have been missed.
      const acFollowed = state.acFollowed && retained
      const firmware = message.body.online ? message.body.fw : state.firmware
      const onlineSince = onlineTime(state, message.body, receivedAt, retained)
      return { ...state, status: message.body, onlineSince, firmware, acFollowed }
    }
    case 'telemetry': {
      // The contract does not retain telemetry. If a broker does, its age is unknown.
      if (retained) return state
      const { body } = message
      const outletWorks = body.outlet_ok && body.outlet_temp_c !== null
      return {
        ...state,
        telemetry: { body, receivedAt },
        outletSeen: state.outletSeen || outletWorks,
      }
    }
    case 'state': {
      const { body } = message
      const changed = changeTime(state, body, receivedAt, retained)
      const next = { ...state, ac: { body, receivedAt, retained, changed }, acFollowed: true }
      const { power, source } = body.ac
      const seen = isFollowed(state, retained) && state.ac?.body.ac.power !== power && power !== 'unknown'
      if (!seen || source === null || !SOURCES_WITHOUT_EVENT.includes(source)) return next
      return addEvent(next, body.ts, receivedAt, 'ac_changed', { power, source })
    }
    case 'event': {
      if (retained) return state
      const { ts, type, detail } = message.body
      return addEvent(state, ts, receivedAt, type, detail)
    }
    case 'config/current':
      return { ...state, config: message.body }
    case 'radar/setup':
      return { ...state, radarSetup: message.body }
    case 'cooling':
      return { ...state, cooling: message.body }
    case 'update':
      return { ...state, update: message.body }
    case 'radar/live':
      // One per second: it has its own way to the Radar page, see session.ts.
      return state
    case 'cmd/result':
      // An answer belongs to a command of this page: control.ts follows it.
      return state
  }
}

function onlineTime(
  state: DeviceState,
  status: StatusMessage,
  receivedAt: number,
  retained: boolean,
): number | null {
  if (!status.online) return null
  // A live status of a device that is already online means that it started again.
  return retained && state.onlineSince !== null ? state.onlineSince : receivedAt
}

function addEvent(
  state: DeviceState,
  ts: number | null,
  receivedAt: number,
  type: DeviceEvent['type'],
  detail: DeviceEvent['detail'],
): DeviceState {
  const event = { key: state.nextEventKey, at: shownTime(ts, receivedAt), type, detail }
  return {
    ...state,
    events: [event, ...state.events].slice(0, MAX_EVENTS),
    nextEventKey: state.nextEventKey + 1,
  }
}

/** This live `state` is the next one after the one we have: no change was missed in between. */
function isFollowed(state: DeviceState, retained: boolean): boolean {
  return state.ac !== null && state.acFollowed && !retained
}

// `state.ts` is when the message was sent. The device also sends it at every connection
// and during the compressor wait, so it is the time of the change only for a change we saw.
function changeTime(
  state: DeviceState,
  next: StateMessage,
  receivedAt: number,
  retained: boolean,
): ChangeTime | null {
  const previous = state.ac
  const followed = isFollowed(state, retained)
  if (
    followed &&
    previous !== null &&
    previous.body.ac.power === next.ac.power &&
    previous.body.ac.source === next.ac.source
  ) {
    return previous.changed
  }
  if (next.ts === null && retained) return null
  return { at: shownTime(next.ts, receivedAt), exact: followed }
}

/** Our own connection to the broker is gone: whether the device is online is unknown again. */
export function connectionLost(state: DeviceState): DeviceState {
  return { ...state, status: null, onlineSince: null, acFollowed: false }
}

export function countRejected(state: DeviceState): DeviceState {
  return { ...state, rejected: state.rejected + 1 }
}
