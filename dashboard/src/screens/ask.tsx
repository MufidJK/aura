import { ChevronDown, ChevronUp } from 'lucide-react'
import { useEffect, useRef, useState, useSyncExternalStore } from 'react'
import { flushSync } from 'react-dom'
import { dataUsed } from '@/ask/cards.ts'
import type { Chat, ChatState } from '@/ask/chat.ts'
import { AnswerCard } from '@/components/ask/answer-card.tsx'
import { Composer } from '@/components/ask/composer.tsx'
import { DataUsed } from '@/components/ask/data-used.tsx'
import { Examples } from '@/components/ask/examples.tsx'
import { FirstUse } from '@/components/ask/first-use.tsx'
import { PageTitle } from '@/components/page-title.tsx'
import type { DeviceState } from '@/device/reduce.ts'
import { text } from '@/text/text.ts'

/** A page that is this close to its end counts as at its end. */
const AT_END_PX = 40

/** So that a line does not end between a number and its unit. */
const keepUnits = (answer: string) => answer.replace(/(\d) (?=°C|%)/g, '$1\u00a0')

/** A question: on the right, in a bubble. */
function Asked({ question }: { question: string }) {
  return (
    <li className="flex justify-end">
      <p className="max-w-[85%] rounded-control bg-primary px-3.5 py-2 text-base wrap-break-word text-on-primary">
        <span className="sr-only">{text.ask.you}: </span>
        {question}
      </p>
    </li>
  )
}

/** Everything is plain text: React escapes it, and nothing of an answer becomes HTML or a link. */
function Messages({ messages, pending }: Pick<ChatState, 'messages' | 'pending'>) {
  if (messages.length === 0 && pending === null) return null
  return (
    <ol aria-label={text.ask.chat} className="mt-4 flex flex-col gap-4">
      {messages.map((message) =>
        message.role === 'user' ? (
          <Asked key={message.id} question={message.text} />
        ) : (
          <li key={message.id}>
            <p className="text-base wrap-break-word">
              <span className="sr-only">{text.ask.answer}: </span>
              {keepUnits(message.text)}
            </p>
            {message.card && <AnswerCard card={message.card} />}
          </li>
        ),
      )}
      {pending !== null && (
        <>
          <Asked question={pending} />
          <li className="text-base text-muted-foreground">{text.ask.busy}</li>
        </>
      )}
    </ol>
  )
}

interface AskScreenProps {
  chat: Chat
  device: DeviceState
  connected: boolean
  now: number
}

export function AskScreen({ chat, device, connected, now }: AskScreenProps) {
  const state = useSyncExternalStore(chat.subscribe, chat.getSnapshot)
  const input = useRef<HTMLInputElement>(null)
  const [open, setOpen] = useState(false)
  const words = text.ask
  const ready = chat.available && state.hasCode
  const used = dataUsed({ device, connected }, state.weather, now)
  const started = state.messages.length > 0 || state.pending !== null

  // The newest message is at the end of the page.
  useEffect(() => {
    if (started) document.documentElement.scrollTop = document.documentElement.scrollHeight
  }, [started, state.messages.length, state.pending])

  // A keyboard that opens or closes changes the height of the window. A page that was at its end stays
  // there, and somebody who has scrolled up to read is left alone.
  useEffect(() => {
    if (!started) return
    const root = document.documentElement
    const isAtEnd = () => root.scrollHeight - root.scrollTop - window.innerHeight <= AT_END_PX
    // Remembered while scrolling: when `resize` runs, the window already has its new height.
    let atEnd = isAtEnd()
    const onScroll = () => {
      atEnd = isAtEnd()
    }
    const onResize = () => {
      if (atEnd) root.scrollTop = root.scrollHeight
    }
    window.addEventListener('scroll', onScroll, { passive: true })
    window.addEventListener('resize', onResize)
    return () => {
      window.removeEventListener('scroll', onScroll)
      window.removeEventListener('resize', onResize)
    }
  }, [started])

  const pick = (question: string) => {
    flushSync(() => chat.setDraft(question))
    input.current?.focus()
    input.current?.setSelectionRange(question.length, question.length)
  }

  return (
    <div className="wide:grid wide:grid-cols-[minmax(0,1fr)_320px] wide:gap-x-14">
      {/* At least as high as the window, so the input is at its bottom also in a short chat. */}
      <div className="flex min-h-[calc(100dvh-var(--bottom-bar)-130px)] min-w-0 flex-col wide:min-h-[calc(100dvh-130px)]">
        <PageTitle className="text-2xl font-bold">{words.title}</PageTitle>

        {!chat.available && (
          <div className="mt-3">
            <p className="text-base">{words.needsOnline}</p>
            <p className="mt-1.5 text-muted-foreground">{words.needsOnlineHelp}</p>
          </div>
        )}
        {chat.available && !state.hasCode && <FirstUse wrong={state.notice === 'code'} onSave={chat.saveCode} />}

        {ready && (
          <>
            <div className="mt-3 border-y border-border wide:hidden">
              <button
                type="button"
                aria-expanded={open}
                aria-controls="ask-data"
                onClick={() => setOpen(!open)}
                className="flex min-h-12 w-full items-center gap-3 py-1 text-left -outline-offset-3 active:text-primary"
              >
                <span className="shrink-0 underline-offset-4">{words.dataUsed}</span>
                <span className="min-w-0 flex-1 text-right text-muted-foreground">{used.summary}</span>
                {open ? (
                  <ChevronUp aria-hidden="true" className="size-5 shrink-0" />
                ) : (
                  <ChevronDown aria-hidden="true" className="size-5 shrink-0" />
                )}
              </button>
              <div id="ask-data" hidden={!open} className="pb-3">
                <DataUsed used={used} weather={state.weather !== null} />
              </div>
            </div>

            {!started && (
              <section aria-labelledby="ask-examples-phone" className="mt-5 wide:hidden">
                <h2 id="ask-examples-phone" className="mb-2.5 text-lg font-bold">
                  {words.examplesTitle}
                </h2>
                <Examples onPick={pick} />
              </section>
            )}

            <Messages messages={state.messages} pending={state.pending} />

            {/* It stays above the bar of a phone, and at the bottom of the window of a laptop. */}
            <div className="sticky bottom-(--bottom-bar) mt-auto bg-background pt-4 pb-1 wide:bottom-0 wide:pb-4">
              {state.notice !== null && (
                <p data-slot="ask-notice" className="mb-2 text-warning">
                  {words.notices[state.notice]}
                </p>
              )}
              <Composer
                ref={input}
                draft={state.draft}
                busy={state.pending !== null}
                onDraft={chat.setDraft}
                onSend={() => void chat.send()}
              />
              <p className="mt-2 text-muted-foreground">{words.note}</p>
            </div>
          </>
        )}
      </div>

      {/* It stays. In a window that is lower than itself it scrolls on its own, with room for the focus rings. */}
      {ready && (
        <aside
          aria-labelledby="ask-side"
          className="hidden self-start wide:sticky wide:top-4 wide:-mx-1.5 wide:block wide:max-h-[calc(100dvh-3rem)] wide:overflow-y-auto wide:px-1.5 wide:pb-1.5"
        >
          <h2 id="ask-side" className="mb-1.5 text-lg font-bold">
            {words.dataUsed}
          </h2>
          <DataUsed used={used} weather={state.weather !== null} />
          <section aria-labelledby="ask-examples" className="mt-5 border-t border-border pt-5">
            <h2 id="ask-examples" className="mb-2.5 text-lg font-bold">
              {words.examplesTitle}
            </h2>
            <Examples onPick={pick} />
          </section>
        </aside>
      )}
    </div>
  )
}
