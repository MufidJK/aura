// Development broker: `npm run dev:broker`. Only this computer can reach it.
import { createDevBroker, DEV_DEVICE, DEV_MEMBER } from './broker.ts'

const MQTT_PORT = 1883
const WEBSOCKET_PORT = 9001

const time = () => new Date().toLocaleTimeString('en-GB')

try {
  const broker = await createDevBroker({
    mqttPort: MQTT_PORT,
    wsPort: WEBSOCKET_PORT,
    deviceId: 'aura-01',
    log: (line) => console.log(`${time()}  ${line}`),
  })
  console.log(`Development broker on 127.0.0.1: MQTT ${MQTT_PORT}, WebSocket ${WEBSOCKET_PORT}`)
  console.log('Example accounts, for development only:')
  console.log(`  dashboard  ${DEV_MEMBER.username}  ${DEV_MEMBER.password}`)
  console.log(`  device     ${DEV_DEVICE.username}  ${DEV_DEVICE.password}`)
  console.log('Ctrl+C stops it.')
  process.on('SIGINT', () => void broker.close().then(() => process.exit(0)))
} catch (error) {
  const { code, port, message } = error as NodeJS.ErrnoException & { port?: number }
  if (code === 'EADDRINUSE') {
    console.error(`Port ${port} is busy. Mosquitto may be running: stop it, or use it instead.`)
  } else {
    console.error(`The broker did not start: ${message}`)
  }
  process.exit(1)
}
