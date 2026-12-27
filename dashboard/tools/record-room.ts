// Room recorder: `npm run record:room -- --out <folder>`. It saves the room temperature that
// AURA already sends, to test the cooling forecast. Only the login and the timers are here:
// room-recorder.ts listens, and room-log.ts decides what is written.
import { join } from 'node:path'
import { parseArgs } from 'node:util'
import { loadEnv } from 'vite'
import { resolveBrokerUrl } from '../src/connection/broker-url.ts'
import { isDeviceId } from '../src/contract/topics.ts'
import { checkOutFolder } from './room-log.ts'
import { startRecorder } from './room-recorder.ts'
import { ask } from './terminal.ts'

const USAGE = `Usage: npm run record:room -- --out <folder outside the repository>
It asks for the email and the password of the dashboard. Stop with Ctrl+C.`

function fail(message: string): never {
  console.error(message)
  process.exit(1)
}

function outFolder(): string {
  let out: string | undefined
  try {
    out = parseArgs({ options: { out: { type: 'string' } } }).values.out
  } catch {
    // The message of parseArgs repeats the argument, which may be a password typed here.
    fail(USAGE)
  }
  if (!out) fail(USAGE)
  try {
    return checkOutFolder(out)
  } catch (error) {
    fail((error as Error).message)
  }
}

const out = outFolder()

// The same settings as the built page: dashboard/.env, or the variables of this terminal.
const env = loadEnv('production', join(import.meta.dirname, '..'))
const deviceId = env.VITE_AURA_DEVICE_ID || 'aura-01'
if (!isDeviceId(deviceId)) fail('VITE_AURA_DEVICE_ID is not a valid device ID. See .env.example.')
// Without an address: the broker on this laptop, like the development page.
const broker = resolveBrokerUrl(env.VITE_MQTT_URL, { protocol: 'http:', hostname: '127.0.0.1' })
if (!broker.ok) {
  fail(
    broker.reason === 'not_encrypted'
      ? 'VITE_MQTT_URL must start with wss:// for a broker that is not on the home network.'
      : 'VITE_MQTT_URL is not a broker address. See .env.example.',
  )
}

let username = ''
let password = ''
try {
  username = (await ask(process.stdin, process.stdout, 'Email: ')).trim()
  password = await ask(process.stdin, process.stdout, 'Password: ', true)
} catch (error) {
  const { message } = error as Error
  fail(message === 'stopped' ? 'stopped' : `${message} Use PowerShell.`)
}

const say = (line: string) => console.log(`${new Date().toLocaleTimeString('en-GB')}  ${line}`)

say(`recording device ${deviceId} into ${out}. Stop with Ctrl+C.`)
const recorder = startRecorder({
  url: broker.url,
  deviceId,
  username,
  password,
  out,
  log: say,
  onRefused: () => process.exit(1),
})
setInterval(recorder.tick, 5_000)

let stopping = false
function quit(): void {
  if (stopping) return
  stopping = true
  void recorder.stop().then(() => {
    say('stopped')
    process.exit(0)
  })
}
// SIGHUP: the window was closed. SIGBREAK: Ctrl+Break on Windows.
for (const signal of ['SIGINT', 'SIGTERM', 'SIGHUP', 'SIGBREAK'] as const) process.on(signal, quit)
