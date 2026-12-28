import { cn } from 'cn'
import { SendHorizontal } from 'lucide-react'
import type { FormEvent, Ref } from 'react'
import { QUESTION_MAX } from '@/ask/contract.ts'
import { Input } from '@/components/ui/input.tsx'
import { text } from '@/text/text.ts'

interface ComposerProps {
  ref: Ref<HTMLInputElement>
  draft: string
  busy: boolean
  onDraft: (draft: string) => void
  onSend: () => void
}

export function Composer({ ref, draft, busy, onDraft, onSend }: ComposerProps) {
  const ready = !busy && draft.trim() !== ''
  const submit = (event: FormEvent) => {
    event.preventDefault()
    if (ready) onSend()
  }

  return (
    <form onSubmit={submit} className="relative">
      <label htmlFor="ask-question" className="sr-only">
        {text.ask.field}
      </label>
      <Input
        ref={ref}
        id="ask-question"
        value={draft}
        onChange={(event) => onDraft(event.target.value)}
        maxLength={QUESTION_MAX}
        placeholder={text.ask.placeholder}
        autoComplete="off"
        enterKeyHint="send"
        className="min-h-13 pr-14 placeholder:text-muted-foreground"
      />
      <button
        type="submit"
        aria-label={text.ask.send}
        aria-disabled={!ready || undefined}
        className={cn(
          'absolute top-1/2 right-1 flex size-11 -translate-y-1/2 items-center justify-center rounded-control border-2',
          ready ? 'border-primary bg-primary text-on-primary active:border-foreground' : 'border-transparent text-muted-foreground',
        )}
      >
        <SendHorizontal aria-hidden="true" className="size-5" />
      </button>
    </form>
  )
}
