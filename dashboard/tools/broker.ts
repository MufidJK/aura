import { createServer as createHttpServer } from 'node:http'
import { createServer as createTcpServer, type AddressInfo, type Server } from 'node:net'
import { Aedes, type Client } from 'aedes'
import { createWebSocketStream, WebSocketServer } from 'ws'
import { commandTopics, deviceTopics } from '../src/contract/topics.ts'

// DEVELOPMENT ONLY. These are public example accounts, and the broker that knows them can
// only be reached from this computer. Never use them anywhere else.
export const DEV_DEVICE = { username: 'aura-01', password: 'dev-only-device' }
/** For trying an update of the simulated device. */
export const DEV_UPDATE_PASSWORD = 'dev-only-update-password'
export const DEV_MEMBER = { username: 'dev@example.com', password: 'dev-only-member' }

/** Not an option on purpose: this broker must never be on the network. */
const HOST = '127.0.0.1'

type Role = 'device' | 'member'

export interface DevBroker {
  mqttPort: number
  wsPort: number
  close: () => Promise<void>
  /** For tests: how many clients have tried to log in, and how many members are here now. */
  connectionAttempts: () => number
  memberCount: () => number
  setMemberPassword: (password: string) => void
  dropConnections: () => void
}

export interface DevBrokerOptions {
  mqttPort: number
  wsPort: number
  deviceId: string
  log?: (line: string) => void
}

export async function createDevBroker(options: DevBrokerOptions): Promise<DevBroker> {
  const { deviceId, log = () => {} } = options
  const deviceWrites = deviceTopics(deviceId)
  const deviceReads = commandTopics(deviceId)
  const roles = new WeakMap<Client, Role>()
  const members = new Set<Client>()
  let memberPassword = DEV_MEMBER.password
  let attempts = 0

  const roleOf = (username?: string, password?: Buffer): Role | null => {
    const secret = password?.toString()
    if (username === DEV_DEVICE.username && secret === DEV_DEVICE.password) return 'device'
    if (username === DEV_MEMBER.username && secret === memberPassword) return 'member'
    return null
  }

  // The access rules of docs/design/DASHBOARD.md section 9.
  const mayPublish = (role: Role | undefined, topic: string): boolean => {
    if (role === 'device') return deviceWrites.includes(topic)
    return role === 'member' && /^aura\/[^/]+\/(cmd|config)$/.test(topic)
  }
  const maySubscribe = (role: Role | undefined, filter: string): boolean => {
    if (role === 'device') return deviceReads.includes(filter)
    return role === 'member' && filter.startsWith('aura/')
  }

  const aedes = await Aedes.createBroker({
    authenticate(client, username, password, done) {
      attempts += 1
      const role = roleOf(username, password)
      if (role !== null) roles.set(client, role)
      if (role === 'member') members.add(client)
      log(role === null ? 'login refused' : `${role} connected`)
      done(null, role !== null)
    },
    // aedes closes the connection after a forbidden publish. Mosquitto only drops the message.
    authorizePublish(client, packet, done) {
      const role = client ? roles.get(client) : undefined
      if (mayPublish(role, packet.topic)) return done(null)
      log(`publish denied: ${role ?? 'unknown'} on ${packet.topic}`)
      done(new Error('Publish denied'))
    },
    authorizeSubscribe(client, subscription, done) {
      const role = roles.get(client)
      if (maySubscribe(role, subscription.topic)) return done(null, subscription)
      log(`subscribe denied: ${role ?? 'unknown'} on ${subscription.topic}`)
      done(null, null)
    },
  })
  aedes.on('clientDisconnect', (client) => {
    members.delete(client)
    log(`${roles.get(client) ?? 'client'} disconnected`)
  })

  const tcp = createTcpServer(aedes.handle)
  const http = createHttpServer()
  const sockets = new WebSocketServer({ server: http })
  sockets.on('connection', (socket, request) => {
    const stream = createWebSocketStream(socket)
    // A browser tab that closes ends the socket without a goodbye. That is not a failure.
    stream.on('error', () => {})
    aedes.handle(stream, request)
  })
  // Without this, a busy port would be thrown by `sockets` a second time.
  sockets.on('error', () => {})

  const close = async () => {
    for (const socket of sockets.clients) socket.terminate()
    await new Promise<void>((resolve) => aedes.close(() => resolve()))
    await Promise.all([stop(tcp), stop(http)])
  }

  try {
    const mqttPort = await listen(tcp, options.mqttPort)
    const wsPort = await listen(http, options.wsPort)
    return {
      mqttPort,
      wsPort,
      close,
      connectionAttempts: () => attempts,
      memberCount: () => members.size,
      setMemberPassword: (password) => {
        memberPassword = password
      },
      dropConnections: () => {
        for (const socket of sockets.clients) socket.terminate()
      },
    }
  } catch (error) {
    await close()
    throw error
  }
}

function listen(server: Server, port: number): Promise<number> {
  return new Promise((resolve, reject) => {
    server.once('error', reject)
    server.listen(port, HOST, () => {
      server.off('error', reject)
      resolve((server.address() as AddressInfo).port)
    })
  })
}

function stop(server: Server): Promise<void> {
  return new Promise((resolve) => (server.listening ? server.close(() => resolve()) : resolve()))
}
