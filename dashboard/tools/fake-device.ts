// Simulated AURA device (SCHEMA v0.5): `npm run dev:device`. Only the keys and the timers
// are here: device-simulator.ts knows how the device behaves, device-client.ts sends and receives.
import { emitKeypressEvents } from 'node:readline'
import { parseArgs } from 'node:util'
import type { Power, Settings } from '../src/contract/outgoing.ts'
import { isDeviceId } from '../src/contract/topics.ts'
import { DEV_DEVICE } from './broker.ts'
import { createDeviceClient } from './device-client.ts'
import { DeviceSimulator, UPDATE_FAILURES } from './device-simulator.ts'

const HELP = `Options (or the environment variable):
  --host      AURA_MQTT_HOST      broker host, default 127.0.0.1
  --port      AURA_MQTT_PORT      broker port, default 1883
  --user      AURA_MQTT_USER      default: the example account of the development broker
  --password  AURA_MQTT_PASSWORD  better as a variable: other programs can read arguments
  --device    AURA_DEVICE_ID      default aura-01
  --fast                          telemetry every 3 s and not every 15 s

The temperature follows the AC: it falls when the AC is on and rises when it is off. This
room is made up, for tests only, and proves nothing about the accuracy of the forecast.`

const KEYS = `Keys:
  o occupied   l leaving   e empty   u unknown
  m moving     s still     + farther   - nearer (50 cm)
  t temperature sensor error on/off
  r radar error on/off     z energies per zone on/off
  v old firmware, without live radar data, forecast and updates, on/off
  a AC on      f AC off    (like the button on the device)
  p cooling forecast: the next situation (made up)
  w the next firmware update fails: the next reason, or none
  i remote codes of the AC learned or not     n answer commands or stay silent
  settings menu on the device:
  1 automatic off on/off   2 next timeout     3 quiet mode on/off
  4 timeout of 2 minutes, which only the serial console allows
  x lose the connection without a goodbye     c come back
  h these keys             q quit`

const MENU_TIMEOUTS_S = [300, 600, 900, 1800, 3600, 7200]
const CONSOLE_TIMEOUT_S = 120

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

const say = (line: string) => console.log(`${new Date().toLocaleTimeString('en-GB')}  ${line}`)

const device = createDeviceClient({
  simulator,
  deviceId: values.device,
  host: values.host,
  port: Number(values.port),
  username: values.user,
  password: values.password,
  log: say,
  onLoginRefused: () => process.exit(1),
})

const sendTelemetry = () => device.send([simulator.telemetry(Date.now())])

function loseConnection(): void {
  device.lose()
  say('connection lost: the broker sends the Last Will. Press c to come back.')
}

function pressAcButton(power: Power): void {
  const { messages, refused, waitSeconds } = simulator.pressAcButton(power, Date.now())
  if (refused) return say(`AC ${power} refused: ${refused}${waitSeconds > 0 ? `, ${waitSeconds} s left` : ''}`)
  device.send(messages)
  say(`AC ${power}`)
}

function switchFirmware(): void {
  const messages = simulator.toggleOldFirmware(Date.now())
  device.send(messages)
  const old = messages.some(({ body }) => body === null)
  say(old ? 'old firmware: does not know radar_live' : 'new firmware: knows radar_live')
}

/** Earlier AC sessions, and the minutes since the AC turned on. */
const COOLING_SITUATIONS = [
  { sessions: 1, minutesOn: 20 },
  { sessions: 3, minutesOn: 8 },
  { sessions: 3, minutesOn: 20 },
  { sessions: 3, minutesOn: 59 },
]
let coolingSituation = 0

function nextCoolingSituation(): void {
  const { sessions, minutesOn } = COOLING_SITUATIONS[coolingSituation++ % COOLING_SITUATIONS.length]!
  device.send(simulator.setCooling(sessions, minutesOn, Date.now()))
  sendTelemetry()
  say(`forecast: ${sessions} earlier AC sessions, AC on for ${minutesOn} minutes`)
}

const UPDATE_OUTCOMES = [...UPDATE_FAILURES, null]
let updateOutcome = 0

function nextUpdateOutcome(): void {
  const failure = UPDATE_OUTCOMES[updateOutcome++ % UPDATE_OUTCOMES.length] ?? null
  simulator.failNextUpdate(failure)
  say(`the next update ${failure === null ? 'works' : `fails: ${failure}`}`)
}

/** The settings menu on the device, or its serial console. */
function changeSettings(change: Partial<Settings>): void {
  device.send(simulator.changeSettings(change, Date.now()))
  const { empty_off, empty_timeout_s, quiet_mode } = simulator.settingsInUse
  say(`settings: automatic off ${empty_off ? 'on' : 'off'} after ${empty_timeout_s} s, quiet mode ${quiet_mode ? 'on' : 'off'}`)
}

function nextTimeout(): number {
  const seconds = simulator.settingsInUse.empty_timeout_s
  return MENU_TIMEOUTS_S.find((choice) => choice > seconds) ?? MENU_TIMEOUTS_S[0]!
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
    device.send(simulator.toggleSensorError(Date.now())),
  ),
  r: change('radar: switched between error and ok', () => device.send(simulator.toggleRadarError(Date.now()))),
  z: () => say(`radar: energies per zone ${simulator.toggleEnergies() ? 'on' : 'off'}`),
  v: switchFirmware,
  p: nextCoolingSituation,
  w: nextUpdateOutcome,
  a: () => pressAcButton('on'),
  f: () => pressAcButton('off'),
  i: () => say(`remote codes of the AC: ${simulator.toggleCodes() ? 'learned' : 'not learned'}`),
  n: () => say(simulator.toggleSilent() ? 'silent: receives commands, does and says nothing' : 'answers again'),
  1: () => changeSettings({ empty_off: !simulator.settingsInUse.empty_off }),
  2: () => changeSettings({ empty_timeout_s: nextTimeout() }),
  3: () => changeSettings({ quiet_mode: !simulator.settingsInUse.quiet_mode }),
  4: () => changeSettings({ empty_timeout_s: CONSOLE_TIMEOUT_S }),
  x: loseConnection,
  c: device.connect,
  h: () => console.log(KEYS),
  q: quit,
}

function quit(): void {
  // A device never says goodbye: without power it is simply gone, and the Last Will is sent.
  device.lose()
  setTimeout(() => process.exit(0), 100)
}

console.log(KEYS)
device.connect()
setInterval(sendTelemetry, values.fast ? 3_000 : 15_000)
setInterval(() => device.send(simulator.tick(Date.now())), 1_000)

emitKeypressEvents(process.stdin)
if (process.stdin.isTTY) process.stdin.setRawMode(true)
process.stdin.on('keypress', (character: string | undefined, key: { ctrl?: boolean; name?: string }) => {
  if (key.ctrl && key.name === 'c') return quit()
  if (character && Object.hasOwn(actions, character)) actions[character]!()
})
