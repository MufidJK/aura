import { TriangleAlert } from 'lucide-react'
import type { ReactNode } from 'react'
import type { Reading, Readings } from '@/device/selectors.ts'
import type { CoolingView } from '@/forecast/view.ts'
import { cn } from 'cn'
import { formatTemperature, formatWhole } from '@/text/format.ts'
import { text } from '@/text/text.ts'

export function SensorError({ className }: { className?: string }) {
  return (
    <span className={cn('inline-flex items-center gap-2 text-warning', className)}>
      <TriangleAlert aria-hidden="true" className="size-5 shrink-0" />
      {text.readings.sensorError}
    </span>
  )
}

/** A placeholder with the size of the value, so nothing moves when the value arrives. */
function Waiting({ className }: { className: string }) {
  return (
    <>
      <span aria-hidden="true" className={cn('inline-block rounded-control bg-border', className)} />
      <span className="sr-only">{text.readings.noValue}</span>
    </>
  )
}

function SmallReading({ label, reading, children }: { label: string; reading: Reading; children: (value: number) => ReactNode }) {
  return (
    <div>
      <dt className="text-muted-foreground">{label}</dt>
      <dd className="mt-0.5 flex min-h-9 items-center text-2xl font-[650] wide:min-h-11 wide:text-[32px]">
        {reading.kind === 'waiting' && <Waiting className="h-7 w-20" />}
        {reading.kind === 'error' && <SensorError className="text-sm" />}
        {reading.kind === 'value' && children(reading.value)}
      </dd>
    </div>
  )
}

/** The first row of the small readings, over the full width: it belongs to the temperature above it. */
function CoolingForecast({ view }: { view: CoolingView }) {
  return (
    <div className="col-span-2">
      <dt className="text-muted-foreground">{text.forecast.title}</dt>
      {view.kind === 'forecast' ? (
        <dd className="mt-0.5 flex min-h-9 flex-wrap items-baseline gap-x-3 wide:min-h-11">
          <span className="text-2xl font-[650] wide:text-[32px]">{text.forecast.about(view.temperatureC)}</span>
          <span className="text-muted-foreground">{text.forecast.range(view.lowC, view.highC)}</span>
        </dd>
      ) : (
        <dd className="mt-0.5">
          {view.kind === 'learning' ? text.forecast.learning(view.sessions) : text.forecast.early}
        </dd>
      )}
    </div>
  )
}

interface ReadingsPanelProps {
  readings: Readings
  cooling: CoolingView | null
  live: boolean
  note: string | null
}

export function ReadingsPanel({ readings, cooling, live, note }: ReadingsPanelProps) {
  const { temperature, humidity, light, outlet } = readings
  return (
    <section aria-labelledby="temperature" className={cn(!live && 'text-muted-foreground')}>
      <h2 id="temperature" className="text-muted-foreground">
        {text.readings.temperature}
      </h2>
      <div className="mt-1 flex min-h-19 items-center wide:min-h-33">
        {temperature.kind === 'waiting' && <Waiting className="h-15 w-44 wide:h-25 wide:w-72" />}
        {temperature.kind === 'error' && <SensorError className="text-2xl font-[650]" />}
        {temperature.kind === 'value' && (
          <p className="flex items-start leading-none font-[650]">
            <span className="text-[76px] leading-none tracking-[-0.045em] wide:text-[132px]">
              {formatTemperature(temperature.value)}
            </span>
            <span className="mt-2 ml-2 text-2xl leading-none wide:mt-4 wide:text-[32px]">°C</span>
          </p>
        )}
      </div>
      <p className="mt-1 min-h-5 text-muted-foreground">{note}</p>
      <dl className="mt-4 grid grid-cols-2 gap-x-4 gap-y-4">
        {cooling && <CoolingForecast view={cooling} />}
        <SmallReading label={text.readings.humidity} reading={humidity}>
          {(value) => `${formatWhole(value)}%`}
        </SmallReading>
        <SmallReading label={text.readings.light} reading={light}>
          {(value) => `${formatWhole(value)} lux`}
        </SmallReading>
        {outlet && (
          <SmallReading label={text.readings.outlet} reading={outlet}>
            {(value) => `${formatTemperature(value)} °C`}
          </SmallReading>
        )}
      </dl>
    </section>
  )
}
