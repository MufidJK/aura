import { cn } from 'cn'
import { Info } from 'lucide-react'
import { memo, useMemo, useState } from 'react'
import { DistanceLine } from '@/components/distance-line.tsx'
import { PageTitle } from '@/components/page-title.tsx'
import { TimeChart } from '@/components/radar/time-chart.tsx'
import { ZoneChart } from '@/components/radar/zone-chart.tsx'
import { Fact, Section } from '@/components/section.tsx'
import { Button } from '@/components/ui/button.tsx'
import type { RadarSetup } from '@/contract/messages.ts'
import type { RadarHistory } from '@/radar/history.ts'
import { timePoints } from '@/radar/selectors.ts'
import { OLD_MS, radarState, SETUP_MS, type RadarState } from '@/radar/state.ts'
import type { RadarFrame, RadarLimits, RadarLogLine, RadarSource } from '@/radar/types.ts'
import { formatCountdown, formatMetres, formatSecond } from '@/text/format.ts'
import { useLanguage } from '@/text/language.ts'
import { farthestZoneText, radarDistanceText, radarLogText, text } from '@/text/text.ts'
import { usePassed } from '@/use-passed.ts'
import { useRadar } from '@/use-radar.ts'

/** Why numbers are missing. Not in the live region: it would be read again and again. */
function StateBox({ state }: { state: keyof typeof text.radar.states }) {
  const { title, help } = text.radar.states[state]
  return (
    <div data-slot="radar-state" className="mt-4 flex gap-3 rounded-control border border-control px-4 py-3">
      <Info aria-hidden="true" className="size-5 shrink-0" />
      <p>
        <strong className="font-bold">{title}</strong>
        <br />
        {help}
      </p>
    </div>
  )
}

function Detected({ name, yes }: { name: string; yes: boolean }) {
  const words = text.radar
  return (
    <div className="flex items-center gap-2.5">
      <span
        aria-hidden="true"
        className={cn('size-3.5 shrink-0 rounded-full border-2', yes ? 'border-primary bg-primary' : 'border-control')}
      />
      <dt className={cn('font-bold', !yes && 'text-muted-foreground')}>{name}</dt>
      <dd className="text-muted-foreground">{yes ? words.distance.yes : words.distance.no}</dd>
    </div>
  )
}

/** Without a frame: nobody knows. That is not the same as "nothing detected". */
function Distance({ frame }: { frame: RadarFrame | undefined }) {
  const words = text.radar
  const distance = frame?.distanceCm ?? null
  return (
    <section aria-labelledby="radar-now" className="border-t border-border pt-5">
      <h2 id="radar-now" className="text-muted-foreground">
        {words.distance.title}
      </h2>
      {/* The same height with and without a distance, so the line under it stays where it is. */}
      <div className="mt-1 flex h-16 items-center justify-between gap-4">
        {distance === null ? (
          <p className="text-2xl leading-tight font-[650] text-muted-foreground">
            {frame === undefined || frame.moving || frame.still ? text.readings.noValue : words.distance.nothing}
          </p>
        ) : (
          <p className="flex items-baseline gap-1.5 leading-none font-[650]">
            <span className="text-[52px] tracking-[-0.04em]">{formatMetres(distance)}</span>
            <span className="text-2xl text-muted-foreground">{words.distance.metres}</span>
          </p>
        )}
        {frame !== undefined && (
          <dl className="grid shrink-0 gap-1.5">
            <Detected name={words.kinds.moving} yes={frame.moving} />
            <Detected name={words.kinds.still} yes={frame.still} />
          </dl>
        )}
      </div>
      <DistanceLine distanceCm={distance} live />
    </section>
  )
}

function Counters({ seconds }: { seconds: RadarHistory['seconds'] }) {
  const words = text.radar
  return (
    <Section id="radar-seconds" title={words.seconds.title}>
      <p className="mt-0.5 text-muted-foreground">{words.seconds.unit}</p>
      <dl className="mt-2.5 flex flex-wrap gap-x-8 gap-y-2">
        {(['still', 'moving', 'empty'] as const).map((kind) => (
          <div key={kind}>
            <dt className="text-muted-foreground">{words.kinds[kind]}</dt>
            <dd className="text-2xl font-[650]">{formatCountdown(Math.floor(seconds[kind]))}</dd>
          </div>
        ))}
      </dl>
    </Section>
  )
}

function Log({ lines }: { lines: readonly RadarLogLine[] }) {
  const words = text.radar
  return (
    <Section id="radar-log" title={words.log.title}>
      <p className="mt-0.5 text-muted-foreground">{words.log.help}</p>
      <ol>
        {lines.map(({ at, kind, distanceCm, move, still }) => (
          <li key={at} className="pt-2.5">
            <div className="flex justify-between gap-4 font-bold">
              <time dateTime={new Date(at).toISOString()}>{formatSecond(at)}</time>
              {distanceCm !== null && <span>{radarDistanceText(distanceCm)}</span>}
            </div>
            <p className="text-muted-foreground">{radarLogText(kind, move, still)}</p>
          </li>
        ))}
      </ol>
    </Section>
  )
}

function Setup({ setup }: { setup: RadarSetup | null }) {
  const words = text.radar
  const known = setup?.ok ? setup : null
  return (
    <Section id="radar-setup" title={words.setup.title}>
      <dl className="mt-1.5">
        <Fact name={words.setup.farthest}>
          {known === null ? text.readings.noValue : farthestZoneText(known.max_move_zone, known.max_still_zone)}
        </Fact>
        <Fact name={words.setup.timeout}>
          {known === null ? text.readings.noValue : words.setup.timeoutValue(known.unoccupied_s)}
        </Fact>
        <Fact name={words.setup.zoneLength}>{words.setup.zoneLengthValue}</Fact>
      </dl>
      <p className="mt-2 text-muted-foreground">{words.setup.help}</p>
    </Section>
  )
}

/** Everything that is drawn, so that a pause can keep it. */
interface View {
  history: RadarHistory
  state: RadarState
  /** False: the newest frame is old, or the device is gone. Then no number may look like "now". */
  live: boolean
  limits: RadarLimits | null
  setup: RadarSetup | null
}

/** The line under the title. */
function lineText({ history, live }: View): string {
  const last = history.frames.at(-1)
  if (last === undefined) return text.readings.noValue
  return live ? text.radar.live : text.readings.lastData(formatSecond(last.at))
}

interface RadarScreenProps {
  source: RadarSource
  connected: boolean
  online: boolean | null
  onlineSince: number | null
  setup: RadarSetup | null
  refused: boolean
}

/** What the radar sees. `memo`, because the page above is drawn every second for its own clock. */
export const RadarScreen = memo(function RadarScreen(props: RadarScreenProps) {
  const { source, connected, online, onlineSince, setup, refused } = props
  // `memo` would keep the old words: this draws the page again when the language changes.
  useLanguage()
  const words = text.radar
  const newest = useRadar(source)
  const last = newest.frames.at(-1)
  const fresh = !usePassed(last?.at ?? null, OLD_MS) && last !== undefined
  const setupMissing = usePassed(setup === null ? onlineSince : null, SETUP_MS)
  const now: View = {
    history: newest,
    state: radarState({ connected, online, refused, setupMissing, frame: last, fresh }),
    live: connected && online === true && fresh,
    limits: source.limits,
    setup,
  }
  const [pause, setPause] = useState<{ at: number; view: View } | null>(null)
  const view = pause?.view ?? now
  const { state, live, limits } = view
  const { frames, seconds, log } = view.history
  const newestShown = frames.at(-1)
  const frame = live && newestShown?.ok ? newestShown : undefined
  // The same list while paused, so the charts are not drawn again.
  const distances = useMemo(() => timePoints(frames, ({ distanceCm }) => distanceCm), [frames])
  const light = useMemo(() => timePoints(frames, ({ lux }) => lux), [frames])

  return (
    <>
      <div className="flex items-center justify-between gap-4">
        <div className="min-w-0">
          <PageTitle className="text-2xl font-bold">{words.title}</PageTitle>
          <p className="mt-0.5 text-muted-foreground">
            {pause === null ? lineText(view) : words.paused(formatSecond(pause.at))}
          </p>
        </div>
        <Button
          variant="quiet"
          size="small"
          onClick={() => setPause(pause === null ? { at: Date.now(), view: now } : null)}
        >
          {pause === null ? words.pause : words.resume}
        </Button>
      </div>
      {state !== 'live' && state !== 'unreachable' && <StateBox state={state} />}
      <div className="mt-6 grid grid-cols-1 gap-7 wide:grid-cols-2 wide:gap-x-14">
        <Distance frame={frame} />
        <Counters seconds={seconds} />
        <ZoneChart
          id="radar-move"
          title={words.zones.move}
          energy={frame?.moveEnergy ?? null}
          limits={limits?.move ?? null}
        />
        <ZoneChart
          id="radar-still"
          title={words.zones.still}
          energy={frame?.stillEnergy ?? null}
          limits={limits?.still ?? null}
        />
        <TimeChart id="radar-distance" title={words.times.distance} unit="distance" points={distances} live={live} />
        <TimeChart id="radar-lux" title={words.times.lux} unit="lux" points={light} live={live} />
        <Log lines={log} />
        <Setup setup={view.setup} />
      </div>
    </>
  )
})
