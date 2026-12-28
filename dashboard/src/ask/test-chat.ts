// A chat for the tests of other pages, which never ask a question. No part of the app imports it.

import { createChat, type ChatDeps } from './chat.ts'

export function testChat(change: Partial<ChatDeps> = {}) {
  let code: string | null = null
  return createChat({
    url: '/api/ask',
    available: true,
    fetch: () => Promise.reject(new Error('This test asks nothing')),
    now: () => Date.now(),
    codes: {
      load: () => code,
      save: (given) => {
        code = given
      },
      clear: () => {
        code = null
      },
    },
    live: () => null,
    ...change,
  })
}
