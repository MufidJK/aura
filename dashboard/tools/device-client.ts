import mqtt, { type MqttClient } from 'mqtt'
import { commandTopic, COMMAND_TOPIC_KINDS } from '../src/contract/topics.ts'
import type { DeviceSimulator, Outgoing } from './device-simulator.ts'

export interface DeviceClientOptions {
  simulator: DeviceSimulator
  deviceId: string
  host: string
  port: number
  username: string
  password: string
  now?: () => number
  reconnectPeriod?: number
  log?: (line: string) => void
  onLoginRefused?: () => void
}

/** An empty message deletes the retained one from the broker. */
const payloadOf = ({ body }: Outgoing): string => (body === null ? '' : JSON.stringify(body))

/** The network side of the simulated device: for the command line and for the tests. */
export function createDeviceClient(options: DeviceClientOptions) {
  const { simulator, deviceId, host, port, username, password } = options
  const { now = Date.now, reconnectPeriod = 3000, log = () => {}, onLoginRefused = () => {} } = options
  let client: MqttClient | null = null

  const send = (messages: Outgoing[]) => {
    // Like the real device: what cannot be sent now is not sent later.
    if (!client?.connected) return
    for (const message of messages) {
      const { topic, qos, retain } = message
      client.publish(topic, payloadOf(message), { qos, retain })
    }
  }

  const receive = (topic: string, payload: Buffer, retained: boolean) => {
    const kind = COMMAND_TOPIC_KINDS.find((name) => commandTopic(deviceId, name) === topic)
    if (!kind) return
    const answers = simulator.receive(kind, payload, retained, now())
    log(`received ${kind}${retained ? ' (retained)' : ''}, ${answers.length} messages in answer`)
    send(answers)
  }

  return {
    send,
    isConnected: () => client?.connected ?? false,

    connect() {
      if (client) return log('already connected')
      const will = simulator.will()
      const next = mqtt.connect({
        protocol: 'mqtt',
        host,
        port,
        username,
        password,
        clientId: `sim-${deviceId}`,
        clean: true,
        keepalive: 60,
        reconnectPeriod,
        queueQoSZero: false,
        resubscribe: false,
        will: { ...will, payload: Buffer.from(payloadOf(will)) },
      })
      client = next
      next.on('message', (topic, payload, packet) => receive(topic, payload, packet.retain))
      next.on('connect', () => {
        log(`connected to ${host}:${port} as ${deviceId}`)
        next.subscribe(COMMAND_TOPIC_KINDS.map((kind) => commandTopic(deviceId, kind)), { qos: 1 })
        send(simulator.connect(now()))
        send([simulator.telemetry(now())])
      })
      next.on('error', (error) => {
        log(`connection problem: ${error.message || 'the broker cannot be reached'}`)
        if ('code' in error && (error.code === 4 || error.code === 5)) onLoginRefused()
      })
    },

    /** Gone without a goodbye, like a device without power: the broker sends the Last Will. */
    lose() {
      if (!client) return log('already disconnected')
      const lost = client
      client = null
      lost.options.reconnectPeriod = 0
      lost.stream.destroy()
      // It may have been between two attempts, and then there is only a timer to stop.
      lost.end(true)
    },
  }
}
