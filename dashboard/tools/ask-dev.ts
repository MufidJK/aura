// `npm run dev` answers /api/ask with the same code as Vercel. With a key in .env it asks the real
// models. Without any key it uses the fake one of fake-models.ts, and says so in the terminal.
// It is a plugin of the development server only: it is in no build.

import type { IncomingMessage, ServerResponse } from 'node:http'
import { Readable } from 'node:stream'
import type { Plugin } from 'vite'
import { createAsk } from '../server/ask/handler.ts'
import { readSettings } from '../server/ask/settings.ts'
import { FAKE_CODE, fakeProviders } from './fake-models.ts'

export function createDevAsk(env: Record<string, string | undefined>, log: (line: string) => void) {
  let settings = readSettings(env)
  const fake = settings.geminiKey === null && settings.groqKey === null
  if (fake) {
    settings = { ...settings, geminiKey: 'fake', code: env.AURA_ASK_CODE?.trim() || FAKE_CODE }
    log('Tanya answers with a FAKE MODEL here: .env has no GEMINI_API_KEY and no GROQ_API_KEY.')
    if (settings.code === FAKE_CODE) log(`Team code of the fake: ${FAKE_CODE}`)
  }
  return createAsk(settings, {
    fetch,
    now: () => Date.now(),
    log,
    scheme: 'http',
    ...(fake && { providers: fakeProviders }),
  })
}

async function answer(ask: ReturnType<typeof createDevAsk>, incoming: IncomingMessage, outgoing: ServerResponse) {
  const headers = new Headers()
  for (const [name, value] of Object.entries(incoming.headers)) {
    if (!name.startsWith(':') && value !== undefined) headers.set(name, [value].flat().join(', '))
  }
  const method = incoming.method ?? 'GET'
  const request = new Request(`http://${incoming.headers.host}/api/ask`, {
    method,
    headers,
    ...(method === 'POST' && { body: Readable.toWeb(incoming) as ReadableStream, duplex: 'half' }),
  })
  let response = new Response(null, { status: 405 })
  if (method === 'POST') response = await ask.post(request)
  if (method === 'OPTIONS') response = await ask.options(request)
  outgoing.statusCode = response.status
  response.headers.forEach((value, name) => outgoing.setHeader(name, value))
  outgoing.end(Buffer.from(await response.arrayBuffer()))
}

/** `readEnv` runs with the first question, so a test run reads no .env. */
export function askInDevelopment(readEnv: () => Record<string, string | undefined>): Plugin {
  let ask: ReturnType<typeof createDevAsk> | undefined
  return {
    name: 'aura-ask-dev',
    apply: 'serve',
    configureServer(server) {
      server.middlewares.use('/api/ask', (incoming, outgoing) => {
        ask ??= createDevAsk(readEnv(), (line) => console.log(line))
        answer(ask, incoming, outgoing).catch(() => {
          outgoing.statusCode = 500
          outgoing.end()
        })
      })
    },
  }
}
