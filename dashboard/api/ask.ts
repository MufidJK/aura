// The only server code of the dashboard: one Vercel Function for the page "Tanya". The work is in
// server/ask/. Imports here are relative and end in .ts, because a function knows no "@/".

import { createAsk } from '../server/ask/handler.ts'
import { readSettings } from '../server/ask/settings.ts'

// Made once per instance of the function, so the limits and the weather stay between requests.
const ask = createAsk(readSettings(process.env), {
  fetch,
  now: () => Date.now(),
  log: (line) => console.log(line),
})

export async function POST(request: Request): Promise<Response> {
  return ask.post(request)
}

export async function OPTIONS(request: Request): Promise<Response> {
  return ask.options(request)
}
