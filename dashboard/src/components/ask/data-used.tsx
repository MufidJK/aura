import type { dataUsed } from '@/ask/cards.ts'
import { Fact } from '@/components/section.tsx'
import { WeatherSource } from './answer-card.tsx'

/** The same list on a laptop and behind the row of a phone. */
export function DataUsed({ used, weather }: { used: ReturnType<typeof dataUsed>; weather: boolean }) {
  return (
    <>
      {used.why !== null && <p className="text-muted-foreground">{used.why}</p>}
      {used.facts.length > 0 && (
        <dl>
          {used.facts.map(({ name, value }) => (
            <Fact key={name} name={name}>
              {value}
            </Fact>
          ))}
        </dl>
      )}
      {weather && <WeatherSource />}
    </>
  )
}
