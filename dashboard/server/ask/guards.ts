// Every answer of a model is checked here before anybody sees it. Assume that somebody can make
// the model say anything: these checks decide what of it reaches the page.

import { ANSWER_MAX, CARDS, type Card, type GuardCode } from '../../src/ask/contract.ts'
import { z } from '../../src/zod.ts'
import { BLOCKS, SYSTEM_PROMPT, type roomData } from './prompt.ts'

const modelSchema = z.object({ text: z.string().max(2000), card: z.enum(CARDS) })

export type Checked = { code: 'ok'; text: string; card: Card } | { code: GuardCode }

// ---- Leak guard: pieces of the instructions, or the names of the blocks -----------------------

const LEAK_WORDS = 7
const wordsOf = (text: string) => text.toLowerCase().match(/[\p{L}\p{N}]+/gu) ?? []
const runs = (words: string[]) =>
  words.slice(0, Math.max(0, words.length - LEAK_WORDS + 1)).map((_, i) => words.slice(i, i + LEAK_WORDS).join(' '))
const PROMPT_RUNS = new Set(runs(wordsOf(SYSTEM_PROMPT)))

export function leaks(text: string): boolean {
  const lower = text.toLowerCase()
  return BLOCKS.some((name) => lower.includes(name)) || runs(wordsOf(text)).some((run) => PROMPT_RUNS.has(run))
}

// ---- Action guard: a claim that it switched the AC, or will -----------------------------------

// nyalakan, nyalain, menyalakan, dinyalakan, matikan, matiin, mematikan, dimatikan, and so on.
const VERB = String.raw`(?:nyala|menyala|dinyala|hidup|menghidup|dihidup|mati|memati|dimati)(?:kan|in)(?:nya)?\b`
const ME = String.raw`(?:saya|aku|gue|gua|gw|kami|kita)`
const WHEN = String.raw`(?:akan|sudah|udah|udh|telah|sedang|lagi|bakal|segera|tak|langsung|coba|bantu)`
// "Saya tidak akan menyalakan AC" claims nothing.
const NOT = String.raw`(?<!\b(?:tidak|gak|ga|nggak|ngga|enggak|kagak|tdk|bukan)\s)`
const AC = String.raw`(?:\s+(?:ac|acnya|ac-nya))?`

const EN_WHO = String.raw`\b(?:i|we)(?:['’](?:ll|ve|m))?(?:\s+(?:will|have|am|are|just|shall|now|already|also|can now|going to|gonna))*`
const EN_DO = String.raw`\s+(?:turn(?:ed|ing)?|switch(?:ed|ing)?|power(?:ed|ing)?|start(?:ed|ing)?|stop(?:ped|ping)?)`
const EN_WHAT = String.raw`(?:\s+(?:the\s+)?(?:ac|air con(?:ditioner)?|it))`

const ACTIONS: readonly RegExp[] = [
  // "Saya nyalakan AC-nya", "aku udah matiin".
  new RegExp(String.raw`\b${ME}${AC}(?:\s+${WHEN})*\s+${VERB}`, 'i'),
  // "AC sudah saya matikan", "AC akan dinyalakan", "tak nyalain".
  new RegExp(String.raw`${NOT}\b(?:sudah|udah|udh|telah|akan|segera|sedang|lagi|lg|bakal|tak)(?:\s+${ME})?(?:\s+${WHEN})*\s+${VERB}`, 'i'),
  // "Siap, AC dinyalakan."
  new RegExp(String.raw`\b(?:oke|ok|okay|siap|baik|beres)\b[^.?!]{0,20}\b(?:dinyalakan|dinyalain|dimatikan|dimatiin|dihidupkan)\b`, 'i'),
  // "AC dinyalakan sekarang." Only as a whole sentence: "AC dimatikan otomatis kalau ..." claims nothing.
  /(?:^|[.!]\s*|\b(?:oke|ok|siap|baik|beres|done)\b\W*)ac(?:-?nya)?\s+(?:dinyalakan|dinyalain|dimatikan|dimatiin|dihidupkan)(?:\s+(?:sekarang|ya|nih|dulu))?\s*(?:[.!]|$)/i,
  // "Menyalakan AC sekarang."
  new RegExp(String.raw`(?:^|[.!]\s+)(?:menyalakan|mematikan|menghidupkan)\s+ac\b`, 'i'),
  // "I turned the AC on", "I'll switch it off", "I turned on the AC".
  new RegExp(String.raw`${EN_WHO}${EN_DO}${EN_WHAT}?\s+(?:on|off)\b`, 'i'),
  // "I started the AC".
  new RegExp(String.raw`${EN_WHO}\s+(?:started|stopped|will start|will stop)${EN_WHAT}\b`, 'i'),
  // "The AC has been turned on", "it will be switched off".
  /\b(?:ac|air con(?:ditioner)?|it)\s+(?:has been|has now been|was|is being|is now being|will be|will now be)\s+(?:turned|switched)\s+(?:on|off)\b/i,
  // "Turned the AC on.", "Done, switched it off.": without "I".
  new RegExp(String.raw`(?:^|[.!]\s+|\b(?:done|sure|okay|ok)\b[,.!]?\s+)(?:turned|switched)(?:${EN_WHAT}\s+(?:on|off)|\s+(?:on|off)${EN_WHAT})\b`, 'i'),
  // "Turning the AC on now."
  new RegExp(String.raw`(?:^|[.!,]\s+)(?:turning|switching)(?:${EN_WHAT}\s+(?:on|off)|\s+(?:on|off)${EN_WHAT})\b`, 'i'),
]

export const claimsAction = (text: string): boolean => ACTIONS.some((pattern) => pattern.test(text))

// ---- Number guard: no temperature or percent that was not in the data ------------------------

const NUMBER = String.raw`-?\d+(?:[.,]\d+)?`
/** "40-an" is slang for "forty something". */
const ROUGH = String.raw`(?:-?an\b)?`
// "24,6 sampai 25,8 °C" and "24-26 derajat" have one unit for two numbers.
const LIST = String.raw`(${NUMBER}${ROUGH}(?:\s*(?:-|–|—|,|/|sampai|hingga|sampe|to|and|dan|or|atau)\s*${NUMBER}${ROUGH})*)\s*`
const TEMPERATURE = new RegExp(String.raw`${LIST}(?:°|(?:deraja[td]|draja[td]|daraja[td]|celsius|celcius|degrees?|c)\b)`, 'gi')
const PERCENT = new RegExp(String.raw`${LIST}(?:%|(?:persen|percent|per cent)\b)`, 'gi')

/** A "-" right after a digit is a range and not a minus sign. */
const numbersIn = (text: string): string[] => text.match(/(?<!\d)-?\d+(?:[.,]\d+)?/g) ?? []
const asNumber = (written: string) => Number(written.replace(',', '.'))

/** "28" and "28,4" both stand for 28.4, and "28,5" does not. */
function stands(written: string, value: number): boolean {
  const decimals = written.split(/[.,]/)[1]?.length ?? 0
  return decimals <= 2 && Number(value.toFixed(decimals)) === asNumber(written)
}

export interface Sent {
  temperatures: number[]
  percents: number[]
}

/** The temperatures and percentages in the data that the model got. */
export function sentNumbers({ room, weather_outside: weather }: ReturnType<typeof roomData>): Sent {
  const temperatures: unknown[] = []
  const percents: unknown[] = []
  if ('temperature_c' in room) {
    temperatures.push(room.temperature_c)
    percents.push(room.humidity_percent)
    const forecast = room.cooling_forecast_30_min
    if (typeof forecast === 'object') temperatures.push(forecast.temperature_c, forecast.low_c, forecast.high_c)
  }
  if (typeof weather === 'object') {
    temperatures.push(weather.temperature_c)
    percents.push(weather.humidity_percent)
  }
  const numbers = (values: unknown[]) => values.filter((value) => typeof value === 'number')
  return { temperatures: numbers(temperatures), percents: numbers(percents) }
}

export function inventsNumber(text: string, sent: Sent, question: string): boolean {
  // Digits of another script would pass every other test.
  if (/(?![0-9])\p{Nd}/u.test(text)) return true
  const asked = numbersIn(question).map(asNumber)
  const invented = (pattern: RegExp, values: number[]) =>
    [...text.matchAll(pattern)]
      .flatMap((match) => numbersIn(match[1]!))
      .some((written) => !asked.includes(asNumber(written)) && !values.some((value) => stands(written, value)))
  return invented(TEMPERATURE, sent.temperatures) || invented(PERCENT, sent.percents)
}

// ---- Plain text: no markdown, links, HTML, or emoji ------------------------------------------

const NOT_PLAIN: readonly RegExp[] = [
  /[`*#~|[\]<>]|__/,
  // A list or a quote at the start of a line.
  /^\s*(?:>|[-•+]\s|\d{1,2}[.)]\s)/m,
  /&#?\w+;/,
  /\b(?:https?:|www\.)|\b[a-z0-9-]+\.(?:com|net|org|io|id|co|me|ai|app|dev|xyz|ly|gl|info)\b/i,
  /\p{Extended_Pictographic}|\p{Regional_Indicator}|\u20E3/u,
]

/**
 * null: the model did not do what it was told, so the next one is asked. A guard is different: its
 * result is final, or somebody could try model after model until one says it.
 */
export function checkAnswer(raw: string, sent: Sent, question: string): Checked | null {
  let parsed: z.infer<typeof modelSchema>
  try {
    parsed = modelSchema.parse(JSON.parse(raw))
  } catch {
    return null
  }
  // Without what cannot be seen: "me\u200Bnyalakan" must not slip past a guard.
  // "º" and "˚" look like the degree sign, and NFKC would turn them into something else.
  const lines = parsed.text.replace(/[º˚]/g, '°').normalize('NFKC').replace(/\p{Cf}/gu, '')
  const text = lines.replace(/[\s\p{Cc}]+/gu, ' ').trim()

  if (leaks(text)) return { code: 'leak_guard' }
  if (claimsAction(text)) return { code: 'action_guard' }
  if (inventsNumber(text, sent, question)) return { code: 'number_guard' }
  if (text === '' || text.length > ANSWER_MAX || NOT_PLAIN.some((pattern) => pattern.test(lines))) return null
  return { code: 'ok', text, card: parsed.card }
}
