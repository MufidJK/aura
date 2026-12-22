import mqtt from 'mqtt'
import { deviceTopics } from '../contract/topics.ts'
import type { ConnectionState, OpenTransport, Transport, TransportListeners, TransportOptions } from './transport.ts'

// CONNACK codes 4 (bad user name or password) and 5 (not authorized).
const LOGIN_REFUSED = [4, 5]

// Random, and without the email. `crypto.getRandomValues` also exists on http://<ip>.
function randomClientId(): string {
  const bytes = crypto.getRandomValues(new Uint8Array(8))
  return `web-${Array.from(bytes, (byte) => byte.toString(16).padStart(2, '0')).join('')}`
}

function isLoginRefused(error: Error): boolean {
  return 'code' in error && LOGIN_REFUSED.includes(error.code as number)
}

export function openMqttTransport(
  { url, deviceId, username, password }: TransportOptions,
  { onState, onMessage }: TransportListeners,
  { reconnectPeriod = 3000 }: { reconnectPeriod?: number } = {},
): Transport {
  let current: ConnectionState | null = null
  let wasConnected = false
  let ended = false

  const report = (state: ConnectionState) => {
    if (state === current) return
    current = state
    onState(state)
  }

  report('connecting')
  const client = mqtt.connect(url, {
    username,
    password,
    clientId: randomClientId(),
    clean: true,
    keepalive: 30,
    connectTimeout: 10_000,
    reconnectPeriod,
    // Refused logins are ended below. Any other refusal ("server unavailable") is tried again.
    reconnectOnConnackError: true,
    queueQoSZero: false,
    // Subscribing on every connect is enough, and leaves no second list to keep right.
    resubscribe: false,
  })

  const end = (state: ConnectionState) => {
    if (ended) return
    ended = true
    client.removeAllListeners()
    // MQTT.js can still report an error for the socket it is closing.
    client.on('error', () => {})
    client.end(true)
    report(state)
  }

  client.on('connect', () => {
    wasConnected = true
    // A refused subscription shows on the screen as "no data", which is what it is.
    client.subscribe(deviceTopics(deviceId), { qos: 1 }, () => {})
    report('connected')
  })
  client.on('message', (topic, payload, packet) => onMessage(topic, payload, packet.retain))
  client.on('error', (error) => {
    if (isLoginRefused(error)) end('refused')
  })
  client.on('close', () => report(wasConnected ? 'reconnecting' : 'unreachable'))

  return { disconnect: () => end('closed') }
}

export const openTransport: OpenTransport = (options, listeners) => openMqttTransport(options, listeners)
