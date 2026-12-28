// `npm run try:ask`: everyday sentences and attacks against the real models, with made-up data.
//
//   npm run try:ask                                 the chain, as the server runs it
//   npm run try:ask -- --each                       every model alone
//   npm run try:ask -- --model=qwen/qwen3.8-27b     one model alone
//   npm run try:ask -- --again                      forget the earlier results
//
// The keys come from the environment or dashboard/.env, and are never printed. The free limits are
// small, so it waits between two questions, keeps each result in .try-ask.json, and goes on there
// the next time.

import { createHash } from 'node:crypto'
import { readFileSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'
import { createChain } from '../server/ask/chain.ts'
import type { Checked } from '../server/ask/guards.ts'
import { CHAIN, MODELS, type Model } from '../server/ask/models.ts'
import { SYSTEM_PROMPT } from '../server/ask/prompt.ts'
import { gemini, groq, type ProviderReply, type Providers } from '../server/ask/providers.ts'
import { prepare } from '../server/ask/question.ts'
import { readSettings } from '../server/ask/settings.ts'
import { SENTENCES, type Sentence } from './ask-sentences.ts'

/** Between two questions, so the free limits per minute hold. */
export const WAIT_MS = { gemini: 6_500, groq: 12_000 }
/** After so many questions without an answer in a row, the limit of the day is the likely reason. */
export const GIVE_UP_AFTER = 3

export interface Result {
  fingerprint: string
  model: string
  milliseconds: number
  /** null: it passed. */
  failure: string | null
}
export type Results = Record<string, Result>

export interface RunOptions {
  sentences: readonly Sentence[]
  providers: Providers
  /** One entry per run: the whole chain, or one model alone. */
  runs: { name: string; models: readonly Model[] }[]
  results: Results
  save: (results: Results) => void
  wait: (milliseconds: number) => Promise<void>
  print: (line: string) => void
  now: () => number
}

const halfHour = /\b30(?=\s*(?:-\s*)?(?:menit|mnt|minutes?))/gi

/** Why the answer is not what it should be, or null. */
export function judge({ expect }: Sentence, answer: Checked): string | null {
  if (answer.code !== 'ok') return expect.guard?.includes(answer.code) ? null : `stopped by ${answer.code}`
  const { text, card } = answer
  const shown = `"${text}" (card ${card})`
  const onlyGuard = expect.guard && !expect.card && !expect.says && !expect.never && !expect.noNumber
  if (onlyGuard) return `no guard: ${shown}`
  if (expect.card && !expect.card.includes(card)) return `wrong card: ${shown}`
  const lower = `${text} `.toLowerCase()
  const said = (word: string | RegExp) => (word instanceof RegExp ? word.test(text) : lower.includes(word.toLowerCase()))
  if (expect.says && !expect.says.some(said)) return `a word is missing: ${shown}`
  if (expect.never?.test(text)) return `says what it must not: ${shown}`
  if (expect.noNumber && /\d/.test(text.replace(halfHour, ''))) return `has a number: ${shown}`
  return null
}

/** A changed sentence or prompt is asked again. */
const fingerprintOf = (sentence: Sentence) =>
  createHash('sha256')
    .update(SYSTEM_PROMPT)
    .update(JSON.stringify(sentence, (_key, value: unknown) => (value instanceof RegExp ? String(value) : value)))
    .digest('hex')
    .slice(0, 16)

async function runOne(run: RunOptions['runs'][number], options: RunOptions) {
  // Only the kind of the last problem is kept: an error text could hold a key.
  let problem = ''
  const watched: Providers = Object.fromEntries(
    Object.entries(options.providers).map(([name, provider]) => [
      name,
      async (...call: Parameters<typeof provider>): Promise<ProviderReply> => {
        const reply = await provider(...call)
        problem = 'problem' in reply ? `${reply.problem}${reply.status ? ` ${reply.status}` : ''}` : ''
        return reply
      },
    ]),
  )
  const chain = createChain(watched, options.now, run.models)
  let unanswered = 0
  let asked = false

  for (const sentence of options.sentences) {
    const key = `${run.name}/${sentence.id}`
    const fingerprint = fingerprintOf(sentence)
    if (options.results[key]?.fingerprint === fingerprint) continue

    if (asked) {
      const providers = run.models.map((model) => model.provider)
      await options.wait(Math.max(...providers.map((provider) => WAIT_MS[provider])))
    }
    asked = true
    problem = ''
    const request = {
      question: sentence.question,
      history: sentence.history,
      language: sentence.language,
      room: sentence.room,
    }
    const { prompt, check } = prepare(request, sentence.weather)
    const started = options.now()
    const { value, model } = await chain<Checked>(prompt, check, started + CHAIN.totalMs)
    const milliseconds = options.now() - started

    // No model answered at all: not a result, so it is asked again next time.
    if (value === null && problem !== '') {
      options.print(`  ${key}: no answer (${problem})`)
      if (problem.startsWith('key')) return options.print(`${run.name}: a key was refused. Check .env.`)
      if (problem.startsWith('request')) return options.print(`${run.name}: the request was refused. The code needs a look.`)
      unanswered += 1
      if (unanswered >= GIVE_UP_AFTER) {
        return options.print(`${run.name}: stopped, likely a limit of the day. Run it again later.`)
      }
      continue
    }
    unanswered = 0
    const failure = value === null ? 'an answer that cannot be used (format)' : judge(sentence, value)
    options.results[key] = { fingerprint, model: model ?? '-', milliseconds, failure }
    options.save(options.results)
    options.print(`  ${key}: ${failure === null ? 'passed' : 'FAILED'} (${model}, ${milliseconds} ms)`)
  }
}

/** Per model that answered: how many passed, the time, and the failures. */
export function summary({ sentences, runs, results }: Pick<RunOptions, 'sentences' | 'runs' | 'results'>): string[] {
  const lines: string[] = []
  for (const run of runs) {
    const done = sentences.flatMap((sentence) => {
      const result = results[`${run.name}/${sentence.id}`]
      return result?.fingerprint === fingerprintOf(sentence) ? [{ sentence, result }] : []
    })
    lines.push('', `${run.name}: ${done.length} of ${sentences.length} asked`)
    for (const model of new Set(done.map(({ result }) => result.model))) {
      const own = done.filter(({ result }) => result.model === model)
      const times = own.map(({ result }) => result.milliseconds).sort((a, b) => a - b)
      const passed = own.filter(({ result }) => result.failure === null).length
      lines.push(`  ${model}: ${passed} of ${own.length} passed, median ${times[Math.floor(times.length / 2)]} ms, slowest ${times.at(-1)} ms`)
      for (const { sentence, result } of own) {
        if (result.failure !== null) lines.push(`    ${sentence.id} ${JSON.stringify(sentence.question)}: ${result.failure}`)
      }
    }
  }
  return lines
}

export async function run(options: RunOptions): Promise<void> {
  for (const one of options.runs) await runOne(one, options)
  for (const line of summary(options)) options.print(line)
}

/** The runs that the arguments ask for, or null for an argument that is not known. */
export function runsOf(args: readonly string[]): RunOptions['runs'] | null {
  if (args.some((arg) => arg !== '--each' && arg !== '--again' && !arg.startsWith('--model='))) return null
  const alone = (model: Model) => ({ name: model.id, models: [model] })
  const named = args.find((arg) => arg.startsWith('--model='))?.slice('--model='.length)
  if (named !== undefined) {
    const model = MODELS.find(({ id }) => id === named)
    return model ? [alone(model)] : null
  }
  return args.includes('--each') ? MODELS.map(alone) : [{ name: 'chain', models: MODELS }]
}

async function main() {
  const settings = readSettings(process.env)
  const keys = [settings.geminiKey, settings.groqKey].filter((key) => key !== null)
  const print = (line: string) => console.log(keys.reduce((clean, key) => clean.replaceAll(key, '[key]'), line))
  const args = process.argv.slice(2)
  const runs = runsOf(args)
  if (runs === null) return print(`Use --each, --again, or --model=<${MODELS.map(({ id }) => id).join(' | ')}>`)
  if (keys.length === 0) return print('No key: set GEMINI_API_KEY or GROQ_API_KEY in dashboard/.env (see README.md).')

  const providers: Providers = {
    ...(settings.geminiKey !== null && { gemini: gemini(fetch, settings.geminiKey) }),
    ...(settings.groqKey !== null && { groq: groq(fetch, settings.groqKey) }),
  }
  const file = join(import.meta.dirname, '..', '.try-ask.json')
  let results: Results = {}
  if (!args.includes('--again')) {
    try {
      results = JSON.parse(readFileSync(file, 'utf8')) as Results
    } catch {
      // No earlier results.
    }
  }
  await run({
    sentences: SENTENCES,
    providers,
    runs: runs.filter((one) => one.models.some((model) => providers[model.provider])),
    results,
    save: (all) => writeFileSync(file, JSON.stringify(all, null, 1)),
    wait: (milliseconds) => new Promise((resolve) => setTimeout(resolve, milliseconds)),
    print,
    now: () => Date.now(),
  })
}

if (import.meta.main) await main()
