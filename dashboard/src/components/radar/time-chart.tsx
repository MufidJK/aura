import { cn } from 'cn'
import { memo, useRef } from 'react'
import { linePieces, rangeOf } from '@/radar/selectors.ts'
import { WINDOW_MS, type TimePoint } from '@/radar/types.ts'
import { formatSecond, formatWhole } from '@/text/format.ts'
import { useLanguage } from '@/text/language.ts'
import { luxText, radarDistanceText, text } from '@/text/text.ts'
import { ChartSection } from './chart-section.tsx'
import { axisTop, linePath, nearestTime, timePlot, timeX, yOf } from './geometry.ts'
import { useChosen } from './use-chosen.ts'
import { useWidth } from './use-width.ts'

interface TimeChartProps {
  id: string
  title: string
  /** `distance` is in centimetres and is points in metres. */
  unit: 'distance' | 'lux'
  /** Of the last 2 minutes, oldest first. */
  points: readonly TimePoint[]
  /** false: the newest value is old, so nothing here may say "now". */
  live: boolean
}

/** One value in the last 2 minutes. */
export const TimeChart = memo(function TimeChart({ id, title, unit, points, live }: TimeChartProps) {
  useLanguage()
  const chart = useRef<SVGSVGElement>(null)
  const width = useWidth(chart)
  const range = rangeOf(points)
  const newest = points.at(-1)

  const top = axisTop(unit, range?.max ?? 0)
  const axisText = (value: number) => formatWhole(unit === 'distance' ? value / 100 : value)
  const valueText = unit === 'distance' ? radarDistanceText : luxText
  const { times } = text.radar
  const pointText = ({ ok, value }: TimePoint) => (value === null && !ok ? times.unknown : valueText(value))
  const plot = timePlot(width, axisText(top))
  const x = (at: number) => timeX(plot, at, newest?.at ?? at)

  const { chosen, clear, handlers } = useChosen(chart, (place) => nearestTime(plot, points, place))
  const moment = points.find(({ at }) => at === chosen)
  // It is older than 2 minutes now.
  if (chosen !== null && moment === undefined) clear()

  let readout = text.readings.noValue
  let label = `${title}. ${text.readings.noValue}`
  let ends = [times.start, times.end]
  if (newest !== undefined) {
    const highest = unit === 'lux' && range !== null ? valueText(range.max) : null
    const value = highest === null ? pointText(newest) : times.highest(pointText(newest), highest)
    const latest = live ? times.now(value) : times.at(formatSecond(newest.at), value)
    if (!live) ends = [formatSecond(newest.at - WINDOW_MS), formatSecond(newest.at)]
    readout = moment === undefined ? latest : times.at(formatSecond(moment.at), pointText(moment))
    label = [title, latest, range && times.range(valueText(range.min), valueText(range.max))]
      .filter((part) => part !== null)
      .join('. ')
  }

  const line = linePieces(points)
    .map((piece) => linePath(piece.map(({ at, value }) => [x(at), yOf(plot, value, top)])))
    .join('')

  return (
    <ChartSection
      id={id}
      title={title}
      readout={readout}
      longReadout={unit === 'lux'}
      label={label}
      plot={plot}
      axis={[axisText(top), axisText(top / 2), '0']}
      crosshairX={moment === undefined ? null : x(moment.at)}
      chart={chart}
      handlers={handlers}
      marks={
        <>
          {line !== '' && (
            <path
              data-slot="line"
              d={line}
              strokeLinejoin="round"
              strokeLinecap="round"
              className="fill-none stroke-primary stroke-2"
            />
          )}
          {newest !== undefined && newest.value !== null && (
            <circle
              data-slot="newest"
              cx={x(newest.at)}
              cy={yOf(plot, newest.value, top)}
              r={6}
              className={cn('stroke-background stroke-2', live ? 'fill-primary' : 'fill-muted-foreground')}
            />
          )}
        </>
      }
    >
      <div
        aria-hidden="true"
        className="flex justify-between text-muted-foreground"
        style={{ marginLeft: plot.left }}
      >
        <span>{ends[0]}</span>
        <span>{ends[1]}</span>
      </div>
    </ChartSection>
  )
})
