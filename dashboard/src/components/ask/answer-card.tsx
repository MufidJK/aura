import type { CardView } from '@/ask/cards.ts'
import { text } from '@/text/text.ts'

/** The license of Open-Meteo (CC BY 4.0) asks for this link next to its numbers. */
export function WeatherSource() {
  return (
    <a
      href="https://open-meteo.com/"
      target="_blank"
      rel="noreferrer"
      className="inline-flex min-h-11 items-center text-muted-foreground underline underline-offset-4 hover:text-foreground active:text-primary"
    >
      {text.ask.weatherSource}
    </a>
  )
}

/** No box, only a line above and below. It has no AC button: the only one is on the page Kamar. */
export function AnswerCard({ card }: { card: CardView }) {
  return (
    <div data-slot="card" data-card={card.kind} className="mt-2.5 border-y border-border py-3">
      <p className="text-lg font-bold">{card.title}</p>
      {card.lines.map((line) => (
        <p key={line} className="mt-0.5 text-muted-foreground">
          {line}
        </p>
      ))}
      {card.source && <WeatherSource />}
    </div>
  )
}
