import type {
  DeviceMessage,
  EventMessage,
  StateMessage,
  StatusMessage,
  TelemetryMessage,
} from '../contract/messages.ts'

export interface DeviceEvent {
  key: number
  at: number
  type: EventMessage['type']
  detail: EventMessage['detail']
}

/** `exact: false` means "not later than": the change itself was not seen. */
export interface ChangeTime {
  at: number
  exact: boolean
}

export interface DeviceState {
  status: StatusMessage | null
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
  events: DeviceEvent[]
  nextEventKey: number
  rejected: number
}

const MAX_EVENTS = 50

export const initialDeviceState: DeviceState = {
  status: null,
  telemetry: null,
  outletSeen: false,
  ac: null,
  acFollowed: false,
  config: null,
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
      return { ...state, status: message.body, acFollowed }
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
      return { ...state, ac: { body, receivedAt, retained, changed }, acFollowed: true }
    }
    case 'event': {
      if (retained) return state
      const { ts, type, detail } = message.body
      const event = { key: state.nextEventKey, at: shownTime(ts, receivedAt), type, detail }
      return {
        ...state,
        events: [event, ...state.events].slice(0, MAX_EVENTS),
        nextEventKey: state.nextEventKey + 1,
      }
    }
    case 'config/current':
      return { ...state, config: message.body }
    case 'cmd/result':
      // This version sends no commands, so there is nothing to match an answer to.
      return state
  }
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
  const followed = previous !== null && state.acFollowed && !retained
  if (
    followed &&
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
  return { ...state, status: null, acFollowed: false }
}

export function countRejected(state: DeviceState): DeviceState {
  return { ...state, rejected: state.rejected + 1 }
}
