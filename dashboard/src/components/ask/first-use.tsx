import { useRef, useState, type FormEvent } from 'react'
import { Button } from '@/components/ui/button.tsx'
import { Input } from '@/components/ui/input.tsx'
import { Label } from '@/components/ui/label.tsx'
import { text } from '@/text/text.ts'

/** What happens with a question, and the team code. */
export function FirstUse({ wrong, onSave }: { wrong: boolean; onSave: (code: string) => void }) {
  const field = useRef<HTMLInputElement>(null)
  const [missing, setMissing] = useState(false)
  const words = text.ask

  const submit = (event: FormEvent) => {
    event.preventDefault()
    const code = field.current?.value.trim() ?? ''
    setMissing(code === '')
    if (code === '') return field.current?.focus()
    onSave(code)
  }

  const bad = missing || wrong
  let help = words.codeHelp
  if (wrong) help = words.notices.code
  if (missing) help = words.codeMissing

  return (
    <form noValidate onSubmit={submit} className="mt-3 flex max-w-[480px] flex-col">
      <p className="text-base">{words.intro}</p>
      <p className="mt-3 text-muted-foreground">{words.privacy}</p>
      <Label htmlFor="ask-code" className="mt-5">
        {words.code}
      </Label>
      <Input
        ref={field}
        id="ask-code"
        type="password"
        // Not the password of the account, so the browser must not fill that one in.
        autoComplete="off"
        maxLength={200}
        aria-invalid={bad || undefined}
        aria-describedby="ask-code-help"
        className="mt-1.5"
      />
      <p id="ask-code-help" className={bad ? 'mt-1.5 text-danger' : 'mt-1.5 text-muted-foreground'}>
        {help}
      </p>
      <Button type="submit" className="mt-3">
        {words.saveCode}
      </Button>
    </form>
  )
}
