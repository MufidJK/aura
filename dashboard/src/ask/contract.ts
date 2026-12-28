// What the Tanya page and its server send each other. Both sides import this file, so it has
// relative paths only (a Vercel Function knows no "@/") and nothing of a browser or of Node.

import { z } from '../zod.ts'

export const QUESTION_MAX = 300
export const HISTORY_MAX = 6
export const HISTORY_TEXT_MAX = 300
export const ANSWER_MAX = 300
export const BODY_MAX_BYTES = 8 * 1024
export const CODE_HEADER = 'x-aura-code'

export const CARDS = ['none', 'room', 'ac', 'forecast', 'presence', 'weather'] as const
export type Card = (typeof CARDS)[number]

/** Fixed words of our own. The words of the weather service never pass the server. */
export const CONDITIONS = [
  'clear',
  'partly_cloudy',
  'cloudy',
  'fog',
  'drizzle',
  'rain',
  'heavy_rain',
  'snow',
  'storm',
  'unknown',
] as const
export type Condition = (typeof CONDITIONS)[number]

const temperature = z.number().min(-20).max(70)
const humidity = z.number().min(0).max(100)

const forecastSchema = z.discriminatedUnion('kind', [
  z.strictObject({ kind: z.literal('forecast'), temperatureC: temperature, lowC: temperature, highC: temperature }),
  z.strictObject({ kind: z.literal('learning') }),
  z.strictObject({ kind: z.literal('early') }),
  z.strictObject({ kind: z.literal('none') }),
])

/**
 * All that the model may hear about the room. Never here: whether somebody is there, the distance,
 * the light, events, the email, the device ID, or when the AC last changed. When the data is old or
 * the device is offline there are no numbers and no AC state, only why.
 */
export const roomSchema = z.discriminatedUnion('data', [
  z.strictObject({
    data: z.literal('live'),
    /** null: that sensor gives nothing. */
    temperatureC: temperature.nullable(),
    humidityPct: humidity.nullable(),
    ac: z.strictObject({ power: z.enum(['on', 'off', 'unknown']), confirmed: z.boolean() }),
    forecast: forecastSchema,
  }),
  z.strictObject({ data: z.enum(['old', 'offline', 'waiting']) }),
])
export type Room = z.infer<typeof roomSchema>

export const requestSchema = z.strictObject({
  question: z.string().min(1).max(QUESTION_MAX),
  history: z
    .array(z.strictObject({ role: z.enum(['user', 'assistant']), text: z.string().max(HISTORY_TEXT_MAX) }))
    .max(HISTORY_MAX),
  language: z.enum(['id', 'en']),
  room: roomSchema,
})
export type AskRequest = z.infer<typeof requestSchema>
export type HistoryEntry = AskRequest['history'][number]

export const weatherSchema = z.strictObject({
  temperatureC: temperature,
  humidityPct: humidity,
  precipitationMm: z.number().min(0).max(1000),
  condition: z.enum(CONDITIONS),
})
export type Weather = z.infer<typeof weatherSchema>

/** Without text from a provider: the app has its own sentence for each code. */
export const FAILURE_CODES = ['code', 'limit', 'day_limit', 'off', 'failed', 'invalid'] as const
export type FailureCode = (typeof FAILURE_CODES)[number]

/** The answer was thrown away, and the app shows a fixed sentence in its place. */
export const GUARD_CODES = ['number_guard', 'action_guard', 'leak_guard'] as const
export type GuardCode = (typeof GUARD_CODES)[number]

export const answerSchema = z.discriminatedUnion('code', [
  z.object({
    code: z.literal('ok'),
    text: z.string().min(1).max(ANSWER_MAX),
    card: z.enum(CARDS),
    weather: weatherSchema.optional(),
  }),
  z.object({ code: z.enum(GUARD_CODES), weather: weatherSchema.optional() }),
  z.object({ code: z.enum(FAILURE_CODES) }),
])
export type AskAnswer = z.infer<typeof answerSchema>
