import { memo, useRef, type ReactNode } from 'react'
import { isDetected } from '@/radar/detect.ts'
import { strongestZone } from '@/radar/selectors.ts'
import { ZONES } from '@/radar/types.ts'
import { useLanguage } from '@/text/language.ts'
import { strongestZoneText, text, zoneText } from '@/text/text.ts'
import { ChartSection } from './chart-section.tsx'
import { limitPath, linePath, nearestZone, yOf, zonePlot, zoneX } from './geometry.ts'
import { useChosen } from './use-chosen.ts'
import { useWidth } from './use-width.ts'

const AXIS = ['100', '50', '0'] as const
const ZONE_NUMBERS = Array.from({ length: ZONES }, (_, zone) => zone)
const ENERGY_LINE = 'fill-none stroke-primary stroke-2'
const LIMIT_LINE = 'fill-none stroke-muted-foreground stroke-2'
const DASHES = '6 4'

interface ZoneChartProps {
  id: string
  title: string
  /** null: no frame yet. */
  energy: readonly number[] | null
  /** null: nobody knows them. A limit of 0: the radar does not use this zone. */
  limits: readonly number[] | null
}

/** The energy in each zone next to its limit. */
export const ZoneChart = memo(function ZoneChart({ id, title, energy, limits }: ZoneChartProps) {
  useLanguage()
  const chart = useRef<SVGSVGElement>(null)
  const plot = zonePlot(useWidth(chart))
  const { chosen, handlers } = useChosen(chart, (x) => (energy === null ? null : nearestZone(plot, x)))
  const limitOf = (zone: number) => (limits === null ? null : (limits[zone] ?? 0))
  const zoneAt = (zone: number) => [zone, energy?.[zone] ?? 0, limitOf(zone)] as const

  let readout = text.readings.noValue
  let label = `${title}. ${text.readings.noValue}`
  if (energy !== null) {
    readout = chosen === null ? strongestZoneText(...zoneAt(strongestZone(energy))) : zoneText(...zoneAt(chosen))
    label = `${title}. ${energy.map((_, zone) => zoneText(...zoneAt(zone))).join('. ')}`
  }

  return (
    <ChartSection
      id={id}
      title={title}
      readout={readout}
      label={label}
      plot={plot}
      axis={AXIS}
      crosshairX={chosen === null || energy === null ? null : zoneX(plot, chosen)}
      chart={chart}
      handlers={handlers}
      marks={
        <>
          {limits !== null && (
            <path data-slot="limit" d={limitPath(plot, limits)} strokeDasharray={DASHES} className={LIMIT_LINE} />
          )}
          {energy !== null && (
            <path
              data-slot="energy"
              d={linePath(energy.map((value, zone) => [zoneX(plot, zone), yOf(plot, value, 100)]))}
              strokeLinejoin="round"
              strokeLinecap="round"
              className={ENERGY_LINE}
            />
          )}
          {energy?.map((value, zone) => {
            const limit = limitOf(zone)
            const detected = limit !== null && isDetected(value, limit)
            return (
              <circle
                key={zone}
                data-slot={detected ? 'detected' : 'not-detected'}
                data-zone={zone}
                cx={zoneX(plot, zone)}
                cy={yOf(plot, value, 100)}
                r={detected ? 6 : 3}
                className={detected ? 'fill-primary stroke-background stroke-2' : 'fill-background stroke-primary stroke-2'}
              />
            )
          })}
        </>
      }
    >
      {/* The label of the picture says all of this already. */}
      <div aria-hidden="true" className="text-muted-foreground">
        <div style={{ marginLeft: plot.left }}>
          <div className="grid grid-cols-9 text-center">
            {ZONE_NUMBERS.map((zone) => (
              <span key={zone}>{zone}</span>
            ))}
          </div>
          <div className="flex justify-between">
            <span>{text.radar.zones.near}</span>
            <span>{text.radar.zones.far}</span>
          </div>
        </div>
        <div className="mt-2 flex flex-wrap gap-x-4 gap-y-1">
          <Legend name={text.radar.zones.energy}>
            <path d="M0 6H18" className={ENERGY_LINE} />
          </Legend>
          {limits !== null && (
            <>
              <Legend name={text.radar.zones.limit}>
                <path d="M1 6H17" strokeDasharray={DASHES} className={LIMIT_LINE} />
              </Legend>
              <Legend name={text.radar.zones.detected}>
                <circle cx="9" cy="6" r="5" className="fill-primary" />
              </Legend>
            </>
          )}
        </div>
      </div>
    </ChartSection>
  )
})

function Legend({ name, children }: { name: string; children: ReactNode }) {
  return (
    <span className="flex items-center gap-2">
      <svg width="18" height="12">
        {children}
      </svg>
      {name}
    </span>
  )
}
