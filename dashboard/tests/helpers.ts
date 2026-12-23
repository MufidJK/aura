import { createDevBroker, DEV_DEVICE, DEV_MEMBER, type DevBroker } from '../tools/broker.ts'
import { openMqttTransport } from '../src/connection/mqtt-transport.ts'
import type { ConnectionState } from '../src/connection/transport.ts'

export const DEVICE_ID = 'aura-01'

export const freeBroker = (ports: { mqttPort?: number; wsPort?: number } = {}): Promise<DevBroker> =>
  createDevBroker({ mqttPort: 0, wsPort: 0, deviceId: DEVICE_ID, ...ports })

export async function until(check: () => boolean, what: string, ms = 5000): Promise<void> {
  const end = Date.now() + ms
  while (!check()) {
    if (Date.now() > end) throw new Error(`Timed out: ${what}`)
    await new Promise((resolve) => setTimeout(resolve, 10))
  }
}

export const pause = (ms: number) => new Promise((resolve) => setTimeout(resolve, ms))

/** A dashboard connection that writes down everything it reports. */
export function watch(wsPort: number, password = DEV_MEMBER.password) {
  const states: ConnectionState[] = []
  const messages: { topic: string; body: unknown; retained: boolean }[] = []
  const transport = openMqttTransport(
    {
      url: `ws://127.0.0.1:${wsPort}/`,
      deviceId: DEVICE_ID,
      username: DEV_MEMBER.username,
      password,
    },
    {
      onState: (state) => states.push(state),
      onMessage: (topic, payload, retained) =>
        messages.push({ topic, body: JSON.parse(new TextDecoder().decode(payload)), retained }),
    },
    { reconnectPeriod: 100 },
  )
  return { states, messages, transport, last: () => states.at(-1) }
}

export { DEV_DEVICE, DEV_MEMBER }
