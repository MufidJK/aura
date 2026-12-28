// What the models get for one question and how their answer is checked. The handler and the test
// with real sentences (tools/try-ask.ts) both come through here.

import type { AskRequest, Weather } from '../../src/ask/contract.ts'
import { clean } from './clean.ts'
import { checkAnswer, sentNumbers } from './guards.ts'
import { roomData, SYSTEM_PROMPT, userMessage } from './prompt.ts'

export function prepare(asked: AskRequest, weather: Weather | null) {
  const question = clean(asked.question)
  // The history comes from the client, so it can be forged. It is data like the question.
  const history = asked.history
    .map(({ role, text }) => ({ role, text: clean(text) }))
    .filter(({ text }) => text !== '')
  const data = roomData(asked.room, weather)
  const sent = sentNumbers(data)
  return {
    prompt: { system: SYSTEM_PROMPT, user: userMessage({ question, history, language: asked.language, data }) },
    check: (answer: string) => checkAnswer(answer, sent, question),
  }
}
