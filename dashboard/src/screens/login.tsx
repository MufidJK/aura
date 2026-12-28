import { CircleAlert } from 'lucide-react'
import { useRef, useState, type FormEvent } from 'react'
import { PageTitle } from '@/components/page-title.tsx'
import { Button } from '@/components/ui/button.tsx'
import { Checkbox } from '@/components/ui/checkbox.tsx'
import { Input } from '@/components/ui/input.tsx'
import { Label } from '@/components/ui/label.tsx'
import type { LoginError } from '@/session/session.ts'
import type { Login } from '@/session/storage.ts'
import { text } from '@/text/text.ts'

interface LoginScreenProps {
  busy: boolean
  error: LoginError | null
  onLogin: (login: Login, remember: boolean) => void
}

export function LoginScreen({ busy, error, onLogin }: LoginScreenProps) {
  // The fields are not React state: a controlled input would copy the password into the DOM.
  const email = useRef<HTMLInputElement>(null)
  const password = useRef<HTMLInputElement>(null)
  const [remember, setRemember] = useState(false)
  const [missing, setMissing] = useState(false)

  const submit = (event: FormEvent) => {
    event.preventDefault()
    if (busy || !email.current || !password.current) return
    const login = { email: email.current.value.trim(), password: password.current.value }
    const empty = !login.email ? email.current : !login.password ? password.current : null
    setMissing(empty !== null)
    if (empty) empty.focus()
    else onLogin(login, remember)
  }

  const message = missing ? text.login.missing : error && !busy ? text.login.errors[error] : null
  const wrong = missing || (error === 'refused' && !busy)

  return (
    <main className="page-padding mx-auto flex min-h-dvh w-full max-w-md flex-col justify-center">
      <PageTitle className="text-[32px] leading-tight font-bold">{text.appName}</PageTitle>
      <p className="mt-1 text-muted-foreground">{text.login.intro}</p>

      <form noValidate onSubmit={submit} className="mt-8 flex flex-col">
        <Label htmlFor="email">{text.login.email}</Label>
        <Input
          ref={email}
          id="email"
          name="email"
          type="email"
          autoComplete="username"
          autoCapitalize="none"
          spellCheck={false}
          maxLength={320}
          aria-invalid={wrong || undefined}
          aria-describedby={message ? 'login-message' : undefined}
          className="mt-1.5"
        />

        <Label htmlFor="password" className="mt-4">
          {text.login.password}
        </Label>
        <Input
          ref={password}
          id="password"
          name="password"
          type="password"
          autoComplete="current-password"
          maxLength={1024}
          aria-invalid={wrong || undefined}
          aria-describedby={message ? 'login-message' : undefined}
          className="mt-1.5"
        />

        <div className="mt-3 flex items-center gap-3">
          <Checkbox
            id="remember"
            checked={remember}
            onCheckedChange={(checked) => setRemember(checked === true)}
          />
          <Label htmlFor="remember" className="flex min-h-11 grow items-center">
            {text.login.remember}
          </Label>
        </div>

        {message && (
          <p
            id="login-message"
            role="alert"
            className="mt-3 flex gap-3 rounded-control bg-danger-surface px-4 py-3 text-danger"
          >
            <CircleAlert aria-hidden="true" className="size-5 shrink-0" />
            {message}
          </p>
        )}

        <Button type="submit" aria-disabled={busy || undefined} className="mt-5">
          {busy ? text.login.busy : text.login.submit}
        </Button>
      </form>
    </main>
  )
}
