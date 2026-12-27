import { z } from '../zod.ts'

/** The reasons of SCHEMA v0.5, section 3.4. */
export const REASONS = [
  'compressor_wait',
  'too_fast',
  'no_code',
  'boot_grace',
  'presence_unknown',
  'presence_degraded',
  'sensor_error',
  'off_code_not_real',
  'automation_on',
  'update_locked',
  'wrong_password',
  'update_running',
  'update_trial',
  'not_newer',
  'failed_before',
  'ac_on',
  'ir_busy',
  'unsupported',
  'invalid',
] as const

const v = z.literal(1)
// Up to the year 9999, so every accepted time can be shown.
const ts = z.int().min(0).max(253_402_300_799).nullable()
// Wide limits: they protect the screen from absurd numbers, they do not judge a sensor.
const reading = z.number().min(-100_000).max(100_000).nullable()
const centimetres = z.number().min(0).max(100_000).nullable()
const seconds = z.number().min(0).max(1_000_000)
const word = z.string().max(64)

const statusSchema = z.discriminatedUnion('online', [
  z.object({ v, online: z.literal(true), fw: word, ts }),
  z.object({ v, online: z.literal(false) }),
])

const telemetrySchema = z.object({
  v,
  ts,
  temp_c: reading,
  humidity_pct: reading,
  temp_sensor: word,
  temp_ok: z.boolean(),
  lux: reading,
  lux_ok: z.boolean(),
  outlet_temp_c: reading,
  outlet_ok: z.boolean(),
  presence: z.enum(['unknown', 'occupied', 'leaving', 'empty']),
  radar: z.object({
    // null when the radar is in error: that is what the firmware sends.
    target: z.enum(['none', 'moving', 'still', 'both']).nullable(),
    moving_cm: centimetres,
    still_cm: centimetres,
    ok: z.boolean(),
  }),
})

const power = z.enum(['on', 'off', 'unknown'])

const stateSchema = z.object({
  v,
  ts,
  ac: z.object({
    power,
    mode: z.enum(['cool', 'dry', 'fan', 'auto', 'heat', 'unknown']).nullable(),
    setpoint_c: reading,
    fan: z.enum(['auto', 'low', 'mid', 'high', 'unknown']).nullable(),
    source: z.enum(['app', 'local', 'button', 'automation', 'schedule', 'remote']).nullable(),
    confirmed: z.boolean(),
  }),
  compressor_wait_s: seconds,
  automation: z.object({ empty_off: z.boolean(), empty_timeout_s: seconds }),
  quiet_mode: z.boolean(),
})

const eventTypes = z.enum([
  'boot',
  'auto_off',
  'schedule_run',
  'remote_seen',
  'cmd_refused',
  'sensor_error',
  'sensor_ok',
  'ac_on_room_empty',
  'room_too_hot',
])

const eventDetailSchema = z.object({
  reset_reason: word.nullable().optional(),
  empty_for_s: seconds.optional(),
  power: power.nullable().optional(),
  sensor: word.nullable().optional(),
  reason: word.nullable().optional(),
  source: word.optional(),
  id: word.optional(),
  retry_after_s: seconds.optional(),
  field: word.optional(),
})

// An unknown type comes from newer firmware. Its detail has no meaning here, so it is dropped.
const eventSchema = z.union([
  z.object({ v, ts, type: eventTypes, detail: eventDetailSchema.default({}) }),
  z
    .object({ v, ts, type: word.refine((type) => !eventTypes.safeParse(type).success) })
    .transform((event) => ({ ...event, type: 'unknown' as const, detail: {} })),
])

const resultSchema = z.object({
  v,
  id: z.string().min(1).max(32),
  ok: z.boolean(),
  reason: word.optional(),
  retry_after_s: seconds.optional(),
})

const currentConfigSchema = z.object({
  v,
  empty_off: z.boolean(),
  empty_timeout_s: seconds,
  quiet_mode: z.boolean(),
  ignored: z.array(word).max(64),
})

const zoneNumbers = z.array(z.number().min(0).max(255)).length(9)
const zone = z.int().min(0).max(8)
const light = { lux: reading, lux_ok: z.boolean() }

const radarSeen = z.object({
  v,
  ts,
  ok: z.literal(true),
  target: z.enum(['none', 'moving', 'still', 'both']),
  moving_cm: centimetres,
  still_cm: centimetres,
  ...light,
})
const radarLiveSchema = z.union([
  radarSeen.extend({ move_energy: zoneNumbers, still_energy: zoneNumbers }),
  radarSeen.extend({ move_energy: z.null(), still_energy: z.null() }),
  z.object({
    v,
    ts,
    ok: z.literal(false),
    target: z.null(),
    moving_cm: z.null(),
    still_cm: z.null(),
    move_energy: z.null(),
    still_energy: z.null(),
    ...light,
  }),
])

const radarSetupSchema = z.discriminatedUnion('ok', [
  z.object({
    v,
    ok: z.literal(true),
    max_move_zone: zone,
    max_still_zone: zone,
    move_limits: zoneNumbers,
    still_limits: zoneNumbers,
    unoccupied_s: seconds,
  }),
  z.object({
    v,
    ok: z.literal(false),
    max_move_zone: z.null(),
    max_still_zone: z.null(),
    move_limits: z.null(),
    still_limits: z.null(),
    unoccupied_s: z.null(),
  }),
])

const coolingSchema = z.object({
  v,
  on_ts: ts,
  step_min: z.int().min(1).max(60),
  sessions: z.array(z.array(reading).max(100)).max(3),
})

const version = z.string().regex(/^\d{1,3}\.\d{1,3}\.\d{1,3}$/)

const updateLast = z.discriminatedUnion('ok', [
  z.object({ version, ok: z.literal(true) }),
  z.object({ version, ok: z.literal(false), reason: word }),
])
const updateSchema = z.discriminatedUnion('state', [
  z.object({ v, state: z.literal('idle'), last: updateLast.nullable() }),
  z.object({ v, state: z.literal('downloading'), version, progress_pct: z.number().min(0).max(100) }),
  z.object({ v, state: z.enum(['restarting', 'trial']), version }),
])

/** One schema for each topic the device writes to. */
export const schemas = {
  status: statusSchema,
  telemetry: telemetrySchema,
  state: stateSchema,
  event: eventSchema,
  'cmd/result': resultSchema,
  'config/current': currentConfigSchema,
  'radar/live': radarLiveSchema,
  'radar/setup': radarSetupSchema,
  cooling: coolingSchema,
  update: updateSchema,
}

export type StatusMessage = z.infer<typeof statusSchema>
export type TelemetryMessage = z.infer<typeof telemetrySchema>
export type StateMessage = z.infer<typeof stateSchema>
export type EventMessage = z.infer<typeof eventSchema>
export type CurrentConfig = z.infer<typeof currentConfigSchema>
export type RadarLiveMessage = z.infer<typeof radarLiveSchema>
export type RadarSetup = z.infer<typeof radarSetupSchema>
export type Cooling = z.infer<typeof coolingSchema>
export type UpdateStatus = z.infer<typeof updateSchema>
export type EventDetail = z.infer<typeof eventDetailSchema>
export type AcSource = NonNullable<StateMessage['ac']['source']>
export type Reason = (typeof REASONS)[number]

export type DeviceMessage = {
  [Kind in keyof typeof schemas]: { kind: Kind; body: z.infer<(typeof schemas)[Kind]> }
}[keyof typeof schemas]
