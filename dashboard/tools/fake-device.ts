// Simulated AURA device (SCHEMA v0.2): `npm run dev:device`. It answers no commands yet.
import { emitKeypressEvents } from 'node:readline'
import { parseArgs } from 'node:util'
import mqtt, { type MqttClient } from 'mqtt'
import { isDeviceId } from '../src/contract/topics.ts'
import { DEV_DEVICE } from './broker.ts'
import { DeviceSimulator, type Outgoing } from './device-simulator.ts'

const HELP = `Options (or the environment variable):
  --host      AURA_MQTT_HOST      broker host, default 127.0.0.1
  --port      AURA_MQTT_PORT      broker port, default 1883
  --user      AURA_MQTT_USER      default: the example account of the development broker
  --password  AURA_MQTT_PASSWORD  better as a variable: other programs can read arguments
  --device    AURA_DEVICE_ID      default aura-01
  --fast                          telemetry every 3 s and not every 30 s`

const KEYS = `Keys:
  o occupied   l leaving   e empty   u unknown
  m moving     s still     + farther   - nearer (50 cm)
  t temperature sensor error on/off
  a AC on      f AC off    (like the button on the device)
  x lose the connection without a goodbye     c come back
  h these keys             q quit`

const { values } = parseArgs({
  options: {
    host: { type: 'string', default: process.env.AURA_MQTT_HOST ?? '127.0.0.1' },
    port: { type: 'string', default: process.env.AURA_MQTT_PORT ?? '1883' },
    user: { type: 'string', default: process.env.AURA_MQTT_USER ?? DEV_DEVICE.username },
    password: { type: 'string', default: process.env.AURA_MQTT_PASSWORD ?? DEV_DEVICE.password },
    device: { type: 'string', default: process.env.AURA_DEVICE_ID ?? 'aura-01' },
    fast: { type: 'boolean', default: false },
    help: { type: 'boolean', default: false },
  },
})

if (values.help) {
  console.log(HELP)
  process.exit(0)
}
if (!isDeviceId(values.device)) {
  console.error('Not a valid device ID: 3 to 24 characters, a-z, 0-9, "-", starting with a letter.')
  process.exit(1)
}

const simulator = new DeviceSimulator(values.device)
let client: MqttClient | null = null

const say = (line: string) => console.log(`${new Date().toLocaleTimeString('en-GB')}  ${line}`)

function send(messages: Outgoing[]): void {
  // Like the real device: what cannot be sent now is not sent later.
  if (!client?.connected) return
  for (const { topic, body, qos, retain } of messages) {
    client.publish(topic, JSON.stringify(body), { qos, retain })
  }
}

const sendTelemetry = () => send([simulator.telemetry(Date.now())])

function connect(): void {
  if (client) return say('already connected')
  const will = simulator.will()
  const next = mqtt.connect({
    protocol: 'mqtt',
    host: values.host,
    port: Number(values.port),
    username: values.user,
    password: values.password,
    clientId: `sim-${values.device}`,
    clean: true,
    keepalive: 60,
    reconnectPeriod: 3000,
    queueQoSZero: false,
    will: { ...will, payload: Buffer.from(JSON.stringify(will.body)) },
  })
  client = next
  next.on('connect', () => {
    say(`connected to ${values.host}:${values.port} as ${values.device}`)
    send(simulator.connect(Date.now()))
    sendTelemetry()
  })
  next.on('error', (error) => {
    say(`connection problem: ${error.message || 'the broker cannot be reached'}`)
    if ('code' in error && (error.code === 4 || error.code === 5)) process.exit(1)
  })
}

function loseConnection(): void {
  if (!client) return say('already disconnected')
  const lost = client
  client = null
  lost.options.reconnectPeriod = 0
  lost.stream.destroy()
  say('connection lost: the broker sends the Last Will. Press c to come back.')
}

function pressAcButton(power: 'on' | 'off'): void {
  const { messages, waitSeconds } = simulator.pressAcButton(power, Date.now())
  if (messages.length === 0) return say(`AC on refused: compressor rest, ${waitSeconds} s left`)
  send(messages)
  say(`AC ${power}`)
}

/** Changes what the sensors see, and sends it at once. */
function change(words: string, action: () => void): () => void {
  return () => {
    action()
    sendTelemetry()
    say(words)
  }
}

const actions: Record<string, () => void> = {
  o: change('presence: occupied', () => simulator.setPresence('occupied')),
  l: change('presence: leaving', () => simulator.setPresence('leaving')),
  e: change('presence: empty', () => simulator.setPresence('empty')),
  u: change('presence: unknown', () => simulator.setPresence('unknown')),
  m: change('radar: moving', () => simulator.setMovement('moving')),
  s: change('radar: still', () => simulator.setMovement('still')),
  '+': change('radar: 50 cm farther', () => simulator.changeDistance(50)),
  '-': change('radar: 50 cm nearer', () => simulator.changeDistance(-50)),
  t: change('temperature sensor: switched between error and ok', () =>
    send(simulator.toggleSensorError(Date.now())),
  ),
  a: () => pressAcButton('on'),
  f: () => pressAcButton('off'),
  x: loseConnection,
  c: connect,
  h: () => console.log(KEYS),
  q: quit,
}

function quit(): void {
  // A device never says goodbye: without power it is simply gone, and the Last Will is sent.
  client?.stream.destroy()
  setTimeout(() => process.exit(0), 100)
}

console.log(KEYS)
connect()
setInterval(sendTelemetry, values.fast ? 3_000 : 30_000)
setInterval(() => send(simulator.tick(Date.now())), 1_000)

emitKeypressEvents(process.stdin)
if (process.stdin.isTTY) process.stdin.setRawMode(true)
process.stdin.on('keypress', (character: string | undefined, key: { ctrl?: boolean; name?: string }) => {
  if (key.ctrl && key.name === 'c') return quit()
  if (character && Object.hasOwn(actions, character)) actions[character]!()
})
