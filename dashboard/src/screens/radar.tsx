import { cn } from 'cn'
import { Info } from 'lucide-react'
import { memo, useMemo } from 'react'
import { DistanceLine } from '@/components/distance-line.tsx'
import { PageTitle } from '@/components/page-title.tsx'
import { TimeChart } from '@/components/radar/time-chart.tsx'
import { ZoneChart } from '@/components/radar/zone-chart.tsx'
import { Fact, Section } from '@/components/section.tsx'
import { Button } from '@/components/ui/button.tsx'
import type { RadarHistory } from '@/radar/history.ts'
import { sampleSource } from '@/radar/sample.ts'
import type { RadarFrame, RadarLogLine, RadarSource } from '@/radar/types.ts'
import { formatCountdown, formatMetres, formatSecond } from '@/text/format.ts'
import { radarDistanceText, radarLogText, text } from '@/text/id.ts'
import { useRadar } from '@/use-radar.ts'

const words = text.radar

/** It goes away together with the sample, not before. */
function SampleNotice() {
  return (
    <div className="mt-4 flex gap-3 rounded-control border border-control px-4 py-3">
      <Info aria-hidden="true" className="size-5 shrink-0" />
      <p>
        <strong className="font-bold">{words.sample.title}</strong>
        <br />
        {words.sample.help}
      </p>
    </div>
  )
}

function Detected({ name, yes }: { name: string; yes: boolean }) {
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

function Distance({ frame }: { frame: RadarFrame | undefined }) {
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
            {frame === undefined ? text.readings.noValue : words.distance.nothing}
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
  return (
    <Section id="radar-log" title={words.log.title}>
      <p className="mt-0.5 text-muted-foreground">{words.log.help}</p>
      <ol>
        {lines.map(({ at, distanceCm, move, still }) => (
          <li key={at} className="pt-2.5">
            <div className="flex justify-between gap-4 font-bold">
              <time dateTime={new Date(at).toISOString()}>{formatSecond(at)}</time>
              {distanceCm !== null && <span>{radarDistanceText(distanceCm)}</span>}
            </div>
            <p className="text-muted-foreground">{radarLogText(move, still)}</p>
          </li>
        ))}
      </ol>
    </Section>
  )
}

/**
 * What the radar sees. The source is chosen here and nowhere else. `memo`, because the page above
 * is drawn every second for its own clock.
 */
export const RadarScreen = memo(function RadarScreen({ source = sampleSource }: { source?: RadarSource }) {
  const { history, pausedAt, togglePause } = useRadar(source)
  const { frames, seconds, log } = history
  const { limits } = source
  const frame = frames.at(-1)
  // The same list while paused, so the charts are not drawn again.
  const distances = useMemo(() => frames.map(({ at, distanceCm }) => ({ at, value: distanceCm })), [frames])
  const light = useMemo(() => frames.map(({ at, lux }) => ({ at, value: lux })), [frames])

  return (
    <>
      <div className="flex items-center justify-between gap-4">
        <div className="min-w-0">
          <PageTitle className="text-2xl font-bold">{words.title}</PageTitle>
          <p className="mt-0.5 text-muted-foreground">
            {pausedAt === null ? words.live : words.paused(formatSecond(pausedAt))}
          </p>
        </div>
        <Button variant="quiet" size="small" onClick={togglePause}>
          {pausedAt === null ? words.pause : words.resume}
        </Button>
      </div>
      <SampleNotice />
      <div className="mt-6 grid grid-cols-1 gap-7 wide:grid-cols-2 wide:gap-x-14">
        <Distance frame={frame} />
        <Counters seconds={seconds} />
        <ZoneChart id="radar-move" title={words.zones.move} energy={frame?.moveEnergy ?? null} limits={limits.move} />
        <ZoneChart id="radar-still" title={words.zones.still} energy={frame?.stillEnergy ?? null} limits={limits.still} />
        <TimeChart id="radar-distance" title={words.times.distance} unit="distance" points={distances} />
        <TimeChart id="radar-lux" title={words.times.lux} unit="lux" points={light} />
        <Log lines={log} />
        <Section id="radar-setup" title={words.setup.title}>
          <dl className="mt-1.5">
            <Fact name={words.setup.farthest}>{words.setup.farthestValue}</Fact>
            <Fact name={words.setup.timeout}>{words.setup.timeoutValue}</Fact>
            <Fact name={words.setup.zoneLength}>{words.setup.zoneLengthValue}</Fact>
          </dl>
          <p className="mt-2 text-muted-foreground">{words.setup.help}</p>
        </Section>
      </div>
    </>
  )
})
