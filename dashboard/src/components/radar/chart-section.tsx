import { cn } from 'cn'
import type { ReactNode, RefObject, SVGProps } from 'react'
import { Section } from '@/components/section.tsx'
import { BELOW_PLOT, PLOT_TOP, type Plot } from './geometry.ts'

interface ChartSectionProps {
  id: string
  title: string
  /** The line under the title: the value now, or the chosen one. */
  readout: string
  /** For a readout that does not fit on one line of a small phone. It always gets the room of two. */
  longReadout?: boolean
  /** What the picture shows, in words, for a screen reader. */
  label: string
  plot: Plot
  /** Top, middle, bottom. */
  axis: readonly [string, string, string]
  crosshairX: number | null
  chart: RefObject<SVGSVGElement | null>
  handlers: SVGProps<SVGSVGElement>
  marks: ReactNode
  children: ReactNode
}

/** What both kinds of charts share. The heights are fixed, so no text or value moves the page. */
export function ChartSection(props: ChartSectionProps) {
  const { id, title, readout, longReadout = false, label, plot, axis } = props
  const { crosshairX, chart, handlers, marks, children } = props
  const lines = [PLOT_TOP, (PLOT_TOP + plot.bottom) / 2, plot.bottom]
  return (
    <Section id={id} title={title}>
      <p
        data-slot="readout"
        className={cn('mt-0.5 text-muted-foreground', longReadout ? 'min-h-10 min-[420px]:min-h-0' : 'truncate')}
      >
        {readout}
      </p>
      <svg
        ref={chart}
        role="img"
        aria-label={label}
        height={plot.bottom + BELOW_PLOT}
        className="mt-3 block w-full touch-pan-y touch-pinch-zoom select-none"
        {...handlers}
      >
        {/* Only the SVG gets the pointer: a mark can disappear under a finger, the SVG cannot. */}
        <g className="pointer-events-none">
          {lines.map((y, index) => (
            <g key={y}>
              <path d={`M${plot.left} ${y}H${plot.right}`} className="stroke-border" />
              <text x={plot.left - 8} y={y + 5} textAnchor="end" className="fill-muted-foreground">
                {axis[index]}
              </text>
            </g>
          ))}
          {crosshairX !== null && (
            <path data-slot="crosshair" d={`M${crosshairX} ${PLOT_TOP}V${plot.bottom}`} className="stroke-control" />
          )}
          {marks}
        </g>
      </svg>
      {children}
    </Section>
  )
}
