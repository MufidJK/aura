import { useRef, useState, type FormEvent } from 'react'
import { Section } from '@/components/section.tsx'
import { Button } from '@/components/ui/button.tsx'
import { Input } from '@/components/ui/input.tsx'
import { Label } from '@/components/ui/label.tsx'
import type { DeviceState } from '@/device/reduce.ts'
import { text, updateAnswerText, updateProgressText } from '@/text/text.ts'
import { canProve } from '@/update/proof.ts'
import { updateBlock, type UpdateRequest } from '@/update/request.ts'
import { useNewestFirmware } from '@/update/use-newest-firmware.ts'
import { isNewer } from '@/update/version.ts'

interface UpdateFormProps {
  version: string
  busy: boolean
  locked: boolean
  help: string
  onUpdate: (password: string) => void
}

function UpdateForm({ version, busy, locked, help, onUpdate }: UpdateFormProps) {
  const words = text.settings.update
  // Not React state: a controlled input would copy the password into the DOM.
  const password = useRef<HTMLInputElement>(null)
  const [missing, setMissing] = useState(false)

  const submit = (event: FormEvent) => {
    event.preventDefault()
    if (locked || !password.current) return
    const { value } = password.current
    setMissing(value === '')
    if (value === '') return password.current.focus()
    password.current.value = ''
    onUpdate(value)
  }

  return (
    <form noValidate onSubmit={submit} className="mt-3 flex flex-col">
      <Label htmlFor="update-password">{words.password}</Label>
      <Input
        ref={password}
        id="update-password"
        type="password"
        // Not the password of the account, so the browser must not fill that one in.
        autoComplete="off"
        maxLength={256}
        aria-invalid={missing || undefined}
        aria-describedby="update-help"
        className="mt-1.5"
      />
      <p id="update-help" className={missing ? 'mt-1.5 text-danger' : 'mt-1.5 text-muted-foreground'}>
        {missing ? words.missing : help}
      </p>
      <Button type="submit" aria-disabled={locked || undefined} className="mt-3">
        {busy ? words.sending : words.start(version)}
      </Button>
    </form>
  )
}

export interface UpdateSectionProps {
  device: DeviceState
  request: UpdateRequest | null
  connected: boolean
  now: number
  onUpdate: (version: string, password: string) => void
}

/** Only for firmware that can update itself: older firmware does not send `update`. */
export function UpdateSection({ device, request, connected, now, onUpdate }: UpdateSectionProps) {
  const words = text.settings.update
  const { newest, checkAgain } = useNewestFirmware()
  const block = updateBlock(request, device, connected, now)
  const progress = updateProgressText(device.update)
  const answer = updateAnswerText(request, now)
  const running = device.update !== null && device.update.state !== 'idle'
  const version = newest.kind === 'known' ? newest.version : null
  const available = version !== null && device.firmware !== null && isNewer(version, device.firmware)

  const help = () => {
    if (block === 'ac_on') return words.acOn
    if (block === 'offline' || block === 'disconnected') return words.offline
    return words.restart
  }

  return (
    <Section id="settings-update" title={words.title}>
      {progress !== null && <p className="mt-1.5">{progress}</p>}
      {!running && (
        <>
          <p className="mt-1.5 text-muted-foreground">
            {newest.kind !== 'known' ? words[newest.kind] : available ? words.available(version) : words.none}
          </p>
          {newest.kind === 'failed' && (
            <Button variant="quiet" size="small" className="mt-3" onClick={checkAgain}>
              {words.checkAgain}
            </Button>
          )}
          {available && !canProve() && <p className="mt-1.5">{words.notSecure}</p>}
          {available && canProve() && (
            <UpdateForm
              version={version}
              busy={block === 'waiting'}
              locked={block !== null}
              help={help()}
              onUpdate={(password) => onUpdate(version, password)}
            />
          )}
          {answer !== null && <p className="mt-2">{answer}</p>}
        </>
      )}
    </Section>
  )
}
