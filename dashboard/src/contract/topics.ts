/** Topic tree of SCHEMA v0.5, section 2. */

export const DEVICE_TOPIC_KINDS = [
  'status',
  'telemetry',
  'state',
  'event',
  'cmd/result',
  'config/current',
  'radar/live',
  'radar/setup',
  'cooling',
  'update',
] as const

export type DeviceTopicKind = (typeof DEVICE_TOPIC_KINDS)[number]

export const COMMAND_TOPIC_KINDS = ['cmd', 'config'] as const

export type CommandTopicKind = (typeof COMMAND_TOPIC_KINDS)[number]

export function isDeviceId(value: string): boolean {
  return /^[a-z][a-z0-9-]{2,23}$/.test(value)
}

function prefix(deviceId: string): string {
  if (!isDeviceId(deviceId)) throw new Error('Not a valid device ID')
  return `aura/${deviceId}/`
}

export function deviceTopics(deviceId: string): string[] {
  return DEVICE_TOPIC_KINDS.map((kind) => prefix(deviceId) + kind)
}

/** What the device listens to, and the only topics that the dashboard writes to. */
export function commandTopic(deviceId: string, kind: CommandTopicKind): string {
  return prefix(deviceId) + kind
}

export function commandTopics(deviceId: string): string[] {
  return COMMAND_TOPIC_KINDS.map((kind) => commandTopic(deviceId, kind))
}

export function parseTopic(deviceId: string, topic: string): DeviceTopicKind | null {
  const start = prefix(deviceId)
  if (!topic.startsWith(start)) return null
  const rest = topic.slice(start.length)
  return DEVICE_TOPIC_KINDS.find((kind) => kind === rest) ?? null
}
