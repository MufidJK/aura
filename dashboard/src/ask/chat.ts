// The chat of the Tanya page. It lives only in memory and outside the page, so it survives a
// change of page and of language, and ends with a logout or when the page closes.
//
// Nothing here can act: no session, no transport, no topic. It reads the room and sends a question.

import { getLanguage } from '../text/language.ts'
import { text } from '../text/text.ts'
import { cardOf, type CardView, type Live } from './cards.ts'
import { postQuestion } from './client.ts'
import { HISTORY_MAX, HISTORY_TEXT_MAX, type AskAnswer, type FailureCode, type Weather } from './contract.ts'
import { roomOf } from './room.ts'

export interface Message {
  id: number
  role: 'user' | 'assistant'
  /** In the language of the moment in which it came. It is not translated later. */
  text: string
  card: CardView | null
}

export interface ChatState {
  messages: readonly Message[]
  /** What is in the input. */
  draft: string
  /** The question whose answer is on its way. */
  pending: string | null
  /** Why the last question has no answer. The question is back in the input. */
  notice: FailureCode | null
  hasCode: boolean
  /** Of the last answer that came with the weather. */
  weather: Weather | null
  /** For the live region: each new one is read once. */
  said: { id: number; text: string } | null
}

/** Where the team code is kept: the same place as the login, so a logout removes it too. */
export interface CodeStore {
  load: () => string | null
  save: (code: string) => void
  clear: () => void
}

export interface ChatDeps {
  url: string
  /** false: this page has no server behind it. */
  available: boolean
  fetch: typeof fetch
  now: () => number
  codes: CodeStore
  /** The room right now, or null when nobody is logged in. */
  live: () => Live | null
}

export type Chat = ReturnType<typeof createChat>

export function createChat(deps: ChatDeps) {
  const listeners = new Set<() => void>()
  let code: string | null = deps.codes.load()
  let nextId = 1
  let running: AbortController | null = null

  const empty = (): ChatState => ({
    messages: [],
    draft: '',
    pending: null,
    notice: null,
    hasCode: code !== null,
    weather: null,
    said: null,
  })
  let state = empty()

  const set = (change: Partial<ChatState>) => {
    state = { ...state, ...change }
    for (const listener of listeners) listener()
  }

  const say = (words: string) => ({ id: nextId++, text: words })

  function answered(question: string, answer: Extract<AskAnswer, { code: 'ok' | `${string}_guard` }>) {
    const live = deps.live()
    if (live === null) return
    const weather = answer.weather ?? state.weather
    const words = answer.code === 'ok' ? answer.text : text.ask.guards[answer.code]
    // A wrong number is replaced by the real ones.
    const kind = answer.code === 'ok' ? answer.card : answer.code === 'number_guard' ? 'room' : 'none'
    const card = cardOf(kind, live, weather, deps.now())
    set({
      messages: [
        ...state.messages,
        { id: nextId++, role: 'user', text: question, card: null },
        { id: nextId++, role: 'assistant', text: words, card },
      ],
      pending: null,
      weather,
      said: say([words, ...(card === null ? [] : [card.title, ...card.lines])].join('. ')),
    })
  }

  function refused(question: string, notice: FailureCode) {
    if (notice === 'code') {
      code = null
      deps.codes.clear()
    }
    set({
      pending: null,
      notice,
      // So that nobody has to type it again.
      draft: state.draft === '' ? question : state.draft,
      hasCode: code !== null,
      said: say(text.ask.notices[notice]),
    })
  }

  return {
    available: deps.available,
    subscribe(listener: () => void) {
      listeners.add(listener)
      return () => void listeners.delete(listener)
    },
    getSnapshot: () => state,

    setDraft(draft: string) {
      set({ draft })
    },

    saveCode(given: string) {
      const trimmed = given.trim()
      if (trimmed === '') return
      code = trimmed
      deps.codes.save(trimmed)
      set({ hasCode: true, notice: null })
    },

    async send(): Promise<void> {
      const question = state.draft.trim()
      const live = deps.live()
      if (question === '' || state.pending !== null || code === null || live === null) return

      const controller = new AbortController()
      running = controller
      const request = {
        question,
        // Only the words of the chat. The cards stay here: one of them can say who is in the room.
        history: state.messages
          .slice(-HISTORY_MAX)
          .map(({ role, text: said }) => ({ role, text: said.slice(0, HISTORY_TEXT_MAX) })),
        language: getLanguage(),
        room: roomOf(live.device, deps.now(), live.connected),
      }
      set({ draft: '', pending: question, notice: null, said: say(text.ask.busy) })

      const answer = await postQuestion(deps.url, deps.fetch, code, request, controller.signal)
      // A logout came in between.
      if (controller.signal.aborted) return
      running = null
      if (answer.code === 'ok' || answer.code.endsWith('_guard')) {
        answered(question, answer as Parameters<typeof answered>[1])
      } else {
        refused(question, answer.code as FailureCode)
      }
    },

    /** After a logout: nothing of the member stays, also not the team code. */
    reset() {
      running?.abort()
      running = null
      code = null
      deps.codes.clear()
      state = empty()
      for (const listener of listeners) listener()
    },
  }
}
