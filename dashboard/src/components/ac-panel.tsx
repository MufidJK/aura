import { cn } from 'cn'
import { Power as PowerIcon, PowerOff } from 'lucide-react'
import { useEffect, useRef } from 'react'
import { Button } from '@/components/ui/button.tsx'
import type { Power } from '@/contract/outgoing.ts'
import { acBlock, isWaiting, onWaitSeconds, retrySeconds, type AcCommand } from '@/device/control.ts'
import type { DeviceState } from '@/device/reduce.ts'
import { acView, type AcView } from '@/device/selectors.ts'
import { formatCountdown, formatMoment } from '@/text/format.ts'
import { acAnswerText, acChangeText, text } from '@/text/id.ts'

interface AcPanelProps {
  device: DeviceState
  command: AcCommand | null
  connected: boolean
  live: boolean
  now: number
  onAc: (power: Power) => void
}

function changeLine(ac: AcView, now: number): string | null {
  if (ac.kind === 'waiting' || ac.power === 'unknown' || ac.source === null) return null
  const change = acChangeText(ac.power, ac.source)
  if (ac.changed === null) return change
  const time = formatMoment(ac.changed.at, now)
  return `${change}, ${ac.changed.exact ? time : text.ac.before(time)}`
}

/** The buttons to show. A pressed button stays until its answer, also if the state is faster. */
function offers(ac: AcView, command: AcCommand | null): Power[] {
  if (ac.kind === 'waiting') return []
  if (ac.power === 'unknown') return ['on', 'off']
  if (command !== null && isWaiting(command)) return [command.power]
  return [ac.power === 'on' ? 'off' : 'on']
}

function buttonText(power: Power, command: AcCommand | null, waitSeconds: number): string {
  if (isWaiting(command) && command?.power === power) return text.ac.sending
  if (power === 'off') return text.ac.turnOff
  return waitSeconds > 0 ? text.ac.wait(formatCountdown(waitSeconds)) : text.ac.turnOn
}

export function AcPanel({ device, command, connected, live, now, onAc }: AcPanelProps) {
  const ac = acView(device)
  const power = ac.kind === 'known' ? ac.power : null
  const change = changeLine(ac, now)
  const known = power === 'on' || power === 'off'
  const Icon = power === 'on' ? PowerIcon : PowerOff

  const buttons = offers(ac, command)
  const waitSeconds = buttons.includes('on') ? onWaitSeconds(command, device, now) : 0
  const refusedForRest = command?.phase === 'refused' && command.reason === 'compressor_wait'
  // The button has the time of the compressor wait, and it is shown only once.
  const answer = acAnswerText(command, now, refusedForRest ? 0 : retrySeconds(command, now))

  // Of two buttons, the pressed one can be the one that goes. The focus then moves to the other.
  const group = useRef<HTMLDivElement>(null)
  const pressed = useRef(false)
  useEffect(() => {
    if (!pressed.current || isWaiting(command)) return
    if (command !== null) pressed.current = false
    if (document.activeElement === document.body) {
      group.current?.querySelector('button')?.focus({ preventScroll: true })
    }
  }, [buttons.length, command])

  return (
    <section
      aria-labelledby="ac"
      className={cn('self-start rounded-panel bg-surface p-5', !live && 'text-muted-foreground')}
    >
      <h2 id="ac" className="flex items-center gap-2.5 text-xl font-bold">
        {known && (
          <Icon aria-hidden="true" className={cn('size-5 shrink-0', live && power === 'on' && 'text-primary')} />
        )}
        {text.ac[power ?? 'waiting']}
      </h2>
      {change && <p className="mt-1.5">{change}</p>}
      {known && !live && <p className="mt-1.5 text-muted-foreground">{text.ac.lastKnown}</p>}
      {known && live && ac.kind === 'known' && !ac.confirmed && (
        <p className="mt-1.5 text-muted-foreground">{text.ac.notConfirmed}</p>
      )}
      {buttons.length > 0 && (
        <div ref={group} className="mt-4 flex flex-wrap gap-3">
          {/* The index as key: one button that turns from "on" to "off" keeps the focus. */}
          {buttons.map((target, index) => {
            const locked = acBlock(target, command, device, connected, now) !== null
            return (
              <Button
                key={index}
                variant={target === 'on' ? 'primary' : 'quiet'}
                aria-disabled={locked || undefined}
                className="w-auto flex-[1_1_144px]"
                onClick={() => {
                  if (locked) return
                  pressed.current = true
                  onAc(target)
                }}
              >
                {buttonText(target, command, waitSeconds)}
              </Button>
            )
          })}
        </div>
      )}
      {waitSeconds > 0 && !refusedForRest && <p className="mt-2 text-muted-foreground">{text.ac.waitReason}</p>}
      {answer !== null && <p className="mt-2 text-foreground">{answer}</p>}
    </section>
  )
}
